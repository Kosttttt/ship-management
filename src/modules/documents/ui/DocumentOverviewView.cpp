#include "modules/documents/ui/DocumentOverviewView.h"

#include "modules/documents/domain/DocumentRevisionLine.h"
#include "modules/documents/domain/DocumentWords.h"
#include "modules/documents/ui/DocumentKindIcons.h"

#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {

constexpr int kIdRole       = Qt::UserRole + 1;
constexpr int kIsFolderRole = Qt::UserRole + 2;

// §3.6's two colours. Plain text for a date that is neither close nor past,
// because a document reviewed on time is not news.
QString reviewStyle(ReviewUrgency urgency)
{
    switch (urgency) {
    case ReviewUrgency::Overdue:
        return QStringLiteral("QLabel { color: #C0392B; font-weight: bold; }");
    case ReviewUrgency::DueSoon:
        return QStringLiteral("QLabel { color: #B9770B; font-weight: bold; }");
    case ReviewUrgency::Scheduled:
    case ReviewUrgency::None:
        break;
    }
    return QString();
}

} // namespace

DocumentOverviewView::DocumentOverviewView(QWidget* parent)
    : QWidget(parent)
{
    m_breadcrumb = new QLabel(QString(), this);
    m_breadcrumb->setObjectName(QStringLiteral("overviewBreadcrumb"));
    m_breadcrumb->setWordWrap(true);
    m_breadcrumb->setEnabled(false); // renders as secondary text

    m_heading = new QLabel(QString(), this);
    m_heading->setObjectName(QStringLiteral("overviewHeading"));
    m_heading->setWordWrap(true);
    QFont headingFont = m_heading->font();
    headingFont.setBold(true);
    headingFont.setPointSize(headingFont.pointSize() + 3);
    m_heading->setFont(headingFont);

    m_subtitle = new QLabel(QString(), this);
    m_subtitle->setObjectName(QStringLiteral("overviewSubtitle"));
    m_subtitle->setWordWrap(true);

    // §3.6. Hidden unless the document has a review date, so a drawing shows
    // nothing rather than "no review".
    m_review = new QLabel(QString(), this);
    m_review->setObjectName(QStringLiteral("overviewReviewLine"));
    m_review->setWordWrap(true);
    m_review->setVisible(false);

    m_contents = new QTreeWidget(this);
    m_contents->setObjectName(QStringLiteral("overviewContents"));
    m_contents->setHeaderHidden(true);
    m_contents->setRootIsDecorated(false);
    m_contents->setColumnCount(2);
    m_contents->header()->setStretchLastSection(false);
    m_contents->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_contents->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);

    // Shown instead of the list when there really is nothing — which is the
    // only time §5 allows "it has none" to appear.
    m_empty = new QLabel(QString(), this);
    m_empty->setObjectName(QStringLiteral("overviewEmptyMessage"));
    m_empty->setWordWrap(true);
    m_empty->setAlignment(Qt::AlignTop | Qt::AlignLeft);

    m_newFolder = new QPushButton(tr("New &folder here"), this);
    m_newFolder->setObjectName(QStringLiteral("overviewNewFolderButton"));
    m_newFolder->setIcon(DocumentKindIcons::folder());

    // One button with three answers, like §3's New ▾: a document is one
    // decision about which kind.
    m_newDocument = new QToolButton(this);
    m_newDocument->setObjectName(QStringLiteral("overviewNewDocumentButton"));
    m_newDocument->setText(tr("New document here"));
    m_newDocument->setPopupMode(QToolButton::InstantPopup);
    m_newDocument->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);

    auto* kinds = new QMenu(m_newDocument);
    const struct {
        SpaceKind   kind;
        const char* name;
        const char* objectName;
    } offered[] = {{SpaceKind::Manual, "Manual…", "overviewNewManualAction"},
                   {SpaceKind::Collection, "Collection…", "overviewNewCollectionAction"},
                   {SpaceKind::File, "File document…", "overviewNewFileAction"}};
    for (const auto& one : offered) {
        QAction* action = kinds->addAction(tr(one.name));
        action->setObjectName(QLatin1String(one.objectName));
        action->setIcon(DocumentKindIcons::forKind(one.kind));
        const SpaceKind kind = one.kind;
        connect(action, &QAction::triggered, this,
                [this, kind] { emit newDocumentRequested(kind); });
    }
    m_newDocument->setMenu(kinds);

    // Its text is set when a document is shown, because only then is it
    // known whether this document holds sections or pages (§4).
    m_newChild = new QPushButton(tr("New section"), this);
    m_newChild->setObjectName(QStringLiteral("overviewNewChildButton"));

    m_publishRevision = new QPushButton(tr("Publish re&vision…"), this);
    m_publishRevision->setObjectName(QStringLiteral("overviewPublishRevisionButton"));
    m_revisions = new QPushButton(tr("Re&visions…"), this);
    m_revisions->setObjectName(QStringLiteral("overviewRevisionsButton"));

    auto* buttons = new QHBoxLayout;
    buttons->setContentsMargins(0, 0, 0, 0);
    buttons->addWidget(m_newFolder);
    buttons->addWidget(m_newDocument);
    buttons->addWidget(m_newChild);
    buttons->addWidget(m_publishRevision);
    buttons->addWidget(m_revisions);
    buttons->addStretch();

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->addWidget(m_breadcrumb);
    layout->addWidget(m_heading);
    layout->addWidget(m_subtitle);
    layout->addWidget(m_review);
    layout->addWidget(m_empty);
    layout->addWidget(m_contents, 1);
    layout->addLayout(buttons);

    // **§3.6: the invitation sits beside its buttons.** The contents tree
    // takes the free room while there is something in it, and is taken out
    // of the layout when there is not — and then this stretch takes the room
    // instead, so "Start with a folder, or with a document at the top level"
    // and the New folder button it is telling the reader about end up next
    // to each other at the top, rather than a sentence halfway up the column
    // and its buttons at the very bottom of the window.
    layout->addStretch();

    connect(m_newFolder, &QPushButton::clicked, this,
            &DocumentOverviewView::newFolderRequested);
    connect(m_newChild, &QPushButton::clicked, this,
            &DocumentOverviewView::newChildRequested);
    connect(m_publishRevision, &QPushButton::clicked, this,
            &DocumentOverviewView::publishRevisionRequested);
    connect(m_revisions, &QPushButton::clicked, this,
            &DocumentOverviewView::revisionsRequested);

    connect(m_contents, &QTreeWidget::itemDoubleClicked, this,
            [this](QTreeWidgetItem* item) {
                if (item == nullptr) {
                    return;
                }
                emit entryActivated(item->data(0, kIdRole).toString(),
                                    item->data(0, kIsFolderRole).toBool());
            });
}

void DocumentOverviewView::setButtons(bool folderButtons, bool childButton,
                                      bool manualButtons)
{
    m_newFolder->setVisible(folderButtons);
    m_newDocument->setVisible(folderButtons);
    m_newChild->setVisible(childButton);
    m_publishRevision->setVisible(manualButtons);
    m_revisions->setVisible(manualButtons);
    applyEnabled();
}

void DocumentOverviewView::applyEnabled()
{
    // Reading is always allowed; creating and publishing are not (§4 of the
    // library spec). Revisions… is a record to read, so it stays available.
    const QString readOnly =
        m_editable ? QString()
                   : tr("This library is managed at the office and is read-only here.");
    for (QWidget* button : {static_cast<QWidget*>(m_newFolder),
                            static_cast<QWidget*>(m_newDocument),
                            static_cast<QWidget*>(m_newChild),
                            static_cast<QWidget*>(m_publishRevision)}) {
        button->setEnabled(m_editable);
        button->setToolTip(readOnly);
    }
}

void DocumentOverviewView::setEditable(bool editable)
{
    m_editable = editable;
    applyEnabled();
}

void DocumentOverviewView::fill(const QList<DocumentOverviewEntry>& entries,
                                const QString&                      emptyMessage)
{
    m_contents->clear();

    for (const DocumentOverviewEntry& entry : entries) {
        auto* item = new QTreeWidgetItem(m_contents);
        item->setText(0, entry.name);
        item->setIcon(0, entry.isFolder ? DocumentKindIcons::folder()
                                        : DocumentKindIcons::forKind(entry.kind));
        item->setData(0, kIdRole, entry.id);
        item->setData(0, kIsFolderRole, entry.isFolder);

        // §5: "with kind and revision". A folder has neither, so its second
        // column stays empty rather than saying "Folder · Rev 0".
        if (!entry.isFolder) {
            item->setText(1, DocumentKindIcons::tooltipFor(entry.kind, entry.revision));
            item->setToolTip(0, DocumentKindIcons::tooltipFor(entry.kind, entry.revision));
        } else {
            item->setToolTip(0, DocumentKindIcons::folderTooltip());
        }
    }

    const bool nothingThere = entries.isEmpty();
    m_empty->setText(nothingThere ? emptyMessage : QString());
    m_empty->setVisible(nothingThere);

    // §3.6. Hidden rather than shown empty: an empty tree with a header row
    // is a box that looks as though it failed to load, and while it is there
    // it holds the whole column open.
    m_contents->setVisible(!nothingThere);
    m_contents->setVisible(!nothingThere);
}

void DocumentOverviewView::showFolder(const QStringList&                  trail,
                                      const QList<DocumentOverviewEntry>& contents)
{
    m_breadcrumb->setText(trail.join(QStringLiteral(" › ")));
    m_heading->setText(trail.isEmpty() ? QString() : trail.last());
    m_subtitle->setText(tr("Folder"));
    m_subtitle->setVisible(true);
    m_review->setVisible(false);

    fill(contents, tr("This folder is empty."));
    setButtons(/*folderButtons=*/true, /*childButton=*/false, /*manualButtons=*/false);
}

void DocumentOverviewView::showDocument(const QStringList&   trail,
                                        const DocumentSpace& document,
                                        const QString& revisionLine,
                                        const QString& reviewLine, ReviewUrgency urgency,
                                        const QList<DocumentOverviewEntry>& sections)
{
    m_breadcrumb->setText(trail.join(QStringLiteral(" › ")));
    m_heading->setText(document.name);

    // "Manual · Rev 4 · Content · effective 12 May 2024", or "Manual · not
    // published yet" — §3.2's line, with the kind in front of it. **Rev 0 is
    // one of the former**: §6 makes it the first revision of every new
    // document, and this subtitle used to report it as nothing published at
    // all.
    QString subtitle = DocumentWords::kindCapitalised(document.kind);
    subtitle += revisionLine.isEmpty() ? tr(" · not published yet")
                                       : tr(" · %1").arg(revisionLine);
    m_subtitle->setText(subtitle);
    m_subtitle->setVisible(true);

    // §3.6: amber within 30 days, red once the day has passed. The colours
    // are the certificates module's, so one application does not warn in two
    // palettes.
    m_review->setText(reviewLine);
    m_review->setVisible(!reviewLine.isEmpty());
    m_review->setStyleSheet(reviewStyle(urgency));

    // §5, fixing §1's bug: this message appears **only** when there really
    // are none, and in the document's own word for them.
    fill(sections, tr("This %1 has no %2 yet.")
                       .arg(DocumentWords::kind(document.kind),
                            DocumentWords::childPlural(document.kind)));

    m_newChild->setText(tr("New %1").arg(DocumentWords::child(document.kind)));
    setButtons(/*folderButtons=*/false, /*childButton=*/true,
               /*manualButtons=*/document.isManual());
}

void DocumentOverviewView::showEmptyLibrary()
{
    m_breadcrumb->setText(QString());
    m_heading->setText(tr("This library is empty."));
    m_subtitle->setVisible(false);
    m_review->setVisible(false);

    fill({}, tr("Start with a folder, or with a document at the top level."));
    setButtons(/*folderButtons=*/true, /*childButton=*/false, /*manualButtons=*/false);
}

void DocumentOverviewView::showMessage(const QString& message)
{
    m_breadcrumb->setText(QString());
    m_heading->setText(QString());
    m_subtitle->setVisible(false);
    m_review->setVisible(false);
    fill({}, message);
    setButtons(/*folderButtons=*/false, /*childButton=*/false, /*manualButtons=*/false);
}
