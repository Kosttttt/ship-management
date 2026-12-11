#include "modules/documents/ui/DocumentRevisionsDialog.h"

#include "modules/documents/domain/DocumentWords.h"

#include "core/HouseDate.h"

#include "modules/documents/data/DocumentAttachmentSets.h"
#include "modules/documents/domain/DocumentRevisionLine.h"
#include "modules/documents/data/DocumentHistoryReader.h"
#include "modules/documents/ui/DocumentRevisionDialog.h"

#include "modules/documents/ui/DocumentWidgetState.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {

// What a page row carries: which revision of it to open, and whether it has
// one before it to be compared with.
constexpr int kRevisionIdRole = Qt::UserRole;
constexpr int kIsChangedRole  = Qt::UserRole + 1;

// Which manual revision a page row belongs to, so that opening it can say
// whether that revision is still the current one
// (document-control-register-spec.md §3.4).
constexpr int kManualRevisionRole = Qt::UserRole + 2;

QString shownDate(const QDateTime& utc)
{
    return HouseDate::text(utc.toLocalTime().date()); // CLAUDE.md §6.2
}

QString markOf(DocumentHistoryReader::RevisionPage::Kind kind)
{
    switch (kind) {
    case DocumentHistoryReader::RevisionPage::Kind::New:
        return DocumentRevisionsDialog::tr("new");
    case DocumentHistoryReader::RevisionPage::Kind::Changed:
        return DocumentRevisionsDialog::tr("changed");
    case DocumentHistoryReader::RevisionPage::Kind::Withdrawn:
        return DocumentRevisionsDialog::tr("withdrawn");
    }
    return QString();
}

// §3.4: "Superseded by Rev N · date", where the date is the current
// revision's effective date, or the day it was published when it has none —
// which every revision published before that step does.
QString supersededMark(const QList<DocumentSpaceRevision>& revisions)
{
    if (revisions.isEmpty()) {
        return QString();
    }
    const DocumentSpaceRevision& current = revisions.first();
    const QDate when = current.effectiveDate.isValid()
                           ? current.effectiveDate
                           : current.publishedAtUtc.toLocalTime().date();
    return DocumentRevisionLine::supersededBy(current.number, when);
}

} // namespace

DocumentRevisionsDialog::DocumentRevisionsDialog(DocumentHistoryReader&  history,
                                                 DocumentImageStore&     images,
                                                 DocumentAttachmentSets& sets,
                                                 QWidget*                parent)
    : QDialog(parent)
    , m_history(history)
    , m_images(images)
    , m_sets(sets)
{
    setObjectName(QStringLiteral("documentRevisionsDialog"));
    setModal(true);
    DocumentWidgetState::rememberSize(this, QStringLiteral("revisions")); // §2.4

    m_tree = new QTreeWidget(this);
    m_tree->setObjectName(QStringLiteral("recordOfRevisionsTree"));
    m_tree->setColumnCount(4);
    m_tree->setHeaderLabels({tr("Revision"), tr("What"), tr("Status"), tr("Note")});
    m_tree->setSelectionBehavior(QAbstractItemView::SelectRows);

    // Its word is set by showFor(), which knows the document (§3.2).
    m_openButton    = new QPushButton(this);
    m_compareButton = new QPushButton(tr("Compare with &previous"), this);
    m_openButton->setObjectName(QStringLiteral("openRevisionPageButton"));
    m_compareButton->setObjectName(QStringLiteral("compareRevisionPageButton"));

    auto* buttonRow = new QHBoxLayout;
    buttonRow->setContentsMargins(0, 0, 0, 0);
    buttonRow->addWidget(m_openButton);
    buttonRow->addWidget(m_compareButton);
    buttonRow->addStretch();

    auto* closeBox = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(closeBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_tree, 1);
    layout->addLayout(buttonRow);
    layout->addWidget(closeBox);

    connect(m_tree, &QTreeWidget::itemSelectionChanged, this,
            &DocumentRevisionsDialog::updateButtons);
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this,
            &DocumentRevisionsDialog::openSelected);
    connect(m_openButton, &QPushButton::clicked, this, &DocumentRevisionsDialog::openSelected);
    connect(m_compareButton, &QPushButton::clicked, this,
            &DocumentRevisionsDialog::compareSelected);
}

bool DocumentRevisionsDialog::showFor(const DocumentSpace& space)
{
    m_space = space;
    setWindowTitle(tr("Record of Revisions — %1").arg(space.name));

    // §3.2: "Open section revision" in a Manual.
    m_openButton->setText(
        tr("&Open %1 revision").arg(DocumentWords::child(space.kind)));

    QList<DocumentSpaceRevision> revisions;
    if (!m_history.listSpaceRevisions(space.id, &revisions)) {
        m_errorString = m_history.errorString();
        return false;
    }

    m_tree->clear();
    m_currentRevision = revisions.isEmpty() ? std::optional<int>()
                                            : std::optional<int>(revisions.first().number);

    // document-control-register-spec.md §3.4: the first row is the current
    // revision — the list is newest first — and every other one says it is
    // superseded by that one.
    const QString superseded = supersededMark(revisions);

    for (const DocumentSpaceRevision& revision : revisions) {
        auto* parent = new QTreeWidgetItem(m_tree);
        parent->setText(0, DocumentRevisionLine::label(revision.number));
        parent->setText(1, shownDate(revision.publishedAtUtc));
        parent->setText(2, revision.number == revisions.first().number ? tr("Current")
                                                                       : superseded);
        parent->setText(3, revision.note);
        parent->setFirstColumnSpanned(false);

        QList<DocumentHistoryReader::RevisionPage> pages;
        if (!m_history.listRevisionPages(revision.id, &pages)) {
            m_errorString = m_history.errorString();
            return false;
        }

        for (const DocumentHistoryReader::RevisionPage& page : pages) {
            auto* child = new QTreeWidgetItem(parent);
            child->setText(0, page.title);
            child->setText(1, markOf(page.kind));
            child->setData(0, kRevisionIdRole, page.pageRevisionId);
            child->setData(0, kManualRevisionRole, revision.number);
            // Only a changed page has something before it to compare with: a
            // new page's revision is its first, and a withdrawal records what
            // the page said when it went.
            child->setData(0, kIsChangedRole,
                           page.kind == DocumentHistoryReader::RevisionPage::Kind::Changed);
        }
        parent->setExpanded(true);
    }

    m_tree->header()->setStretchLastSection(true);
    m_tree->resizeColumnToContents(0);
    updateButtons();
    return true;
}

QString DocumentRevisionsDialog::selectedPageRevisionId() const
{
    const QList<QTreeWidgetItem*> selected = m_tree->selectedItems();
    if (selected.size() != 1) {
        return QString();
    }
    return selected.first()->data(0, kRevisionIdRole).toString();
}

std::optional<int> DocumentRevisionsDialog::selectedManualRevision() const
{
    const QList<QTreeWidgetItem*> selected = m_tree->selectedItems();
    if (selected.size() != 1) {
        return std::nullopt;
    }
    const QVariant stored = selected.first()->data(0, kManualRevisionRole);
    return stored.isValid() ? std::optional<int>(stored.toInt()) : std::nullopt;
}

bool DocumentRevisionsDialog::selectedIsChanged() const
{
    const QList<QTreeWidgetItem*> selected = m_tree->selectedItems();
    if (selected.size() != 1) {
        return false;
    }
    return selected.first()->data(0, kIsChangedRole).toBool();
}

void DocumentRevisionsDialog::updateButtons()
{
    const bool onAPage = !selectedPageRevisionId().isEmpty();
    m_openButton->setEnabled(onAPage);
    m_compareButton->setEnabled(onAPage && selectedIsChanged());
}

void DocumentRevisionsDialog::openSelected()
{
    const QString revisionId = selectedPageRevisionId();
    if (revisionId.isEmpty()) {
        return;
    }

    std::optional<DocumentPageRevision> revision;
    if (!m_history.findPageRevision(revisionId, &revision)) {
        QMessageBox::warning(this, tr("Could not read the revision"), m_history.errorString());
        return;
    }
    if (!revision.has_value()) {
        // §1.3 of documents-layout-spec.md: nothing here fails silently.
        QMessageBox::information(this, tr("That revision is no longer there"),
                                 tr("It may have been removed since this list was read."));
        return;
    }

    // §3.4: the red bar when the manual revision this page belongs to is no
    // longer the one in force.
    QString   banner;
    const auto manualRevision = selectedManualRevision();
    if (m_currentRevision.has_value() && manualRevision.has_value()
        && *manualRevision != *m_currentRevision) {
        banner = DocumentRevisionLine::supersededBanner(*m_currentRevision);
    }

    DocumentRevisionDialog* dialog = DocumentRevisionDialog::view(
        tr("%1 — %2 of %3")
            .arg(revision->title, DocumentRevisionLine::label(revision->number),
                 shownDate(revision->publishedAtUtc)),
        revision->title, revision->content, m_images, this, banner);
    dialog->exec();
    dialog->deleteLater();
}

void DocumentRevisionsDialog::compareSelected()
{
    const QString revisionId = selectedPageRevisionId();
    if (revisionId.isEmpty() || !selectedIsChanged()) {
        return;
    }

    std::optional<DocumentPageRevision> revision;
    if (!m_history.findPageRevision(revisionId, &revision) || !revision.has_value()) {
        QMessageBox::information(this, tr("That revision is no longer there"),
                                 tr("It may have been removed since this list was read."));
        return;
    }

    std::optional<DocumentPageRevision> previous;
    if (!m_history.previousPageRevision(*revision, &previous)) {
        QMessageBox::warning(this, tr("Could not read the revision before it"),
                             m_history.errorString());
        return;
    }
    if (!previous.has_value()) {
        QMessageBox::information(
            this, tr("Nothing to compare"),
            tr("This is the %1's first revision, so there is nothing before it.")
               .arg(DocumentWords::child(m_space.kind)));
        return;
    }

    QList<DocumentAttachmentSets::Change> attachmentChanges;
    if (!m_sets.changesBetween(previous->id, revision->id, &attachmentChanges)) {
        QMessageBox::warning(this, tr("Could not read the revisions' files"),
                             m_sets.errorString());
        return;
    }

    DocumentRevisionDialog* dialog = DocumentRevisionDialog::compareRevisions(
        *previous, *revision, m_images, this, attachmentChanges);
    dialog->exec();
    dialog->deleteLater();
}
