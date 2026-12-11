#include "modules/documents/ui/DocumentPublishDialog.h"

#include "modules/documents/domain/DocumentRevisionLine.h"
#include "modules/documents/ui/DocumentRevisionLineFields.h"
#include "modules/documents/ui/DocumentWidgetState.h"

#include <QDialogButtonBox>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace {

QString describe(DocumentPublisher::PendingChange::Kind kind)
{
    switch (kind) {
    case DocumentPublisher::PendingChange::Kind::New:
        return DocumentPublishDialog::tr("new");
    case DocumentPublisher::PendingChange::Kind::Changed:
        return DocumentPublishDialog::tr("changed");
    case DocumentPublisher::PendingChange::Kind::Withdrawn:
        return DocumentPublishDialog::tr("withdrawn");
    }
    return QString();
}

} // namespace

DocumentPublishDialog::DocumentPublishDialog(const QString& heading, const QString& explanation,
                                             const QString&          willBe,
                                             const QList<LookupItem>& changeTypes,
                                             bool noteRequired, QWidget* parent)
    : QDialog(parent)
    , m_noteRequired(noteRequired)
{
    setWindowTitle(heading);
    setModal(true);
    setObjectName(QStringLiteral("documentPublishDialog"));

    auto* headingLabel = new QLabel(heading, this);
    QFont headingFont  = headingLabel->font();
    headingFont.setBold(true);
    headingLabel->setFont(headingFont);

    auto* explanationLabel = new QLabel(explanation, this);
    explanationLabel->setWordWrap(true);

    // §3.2: the dialog says the number it will create, in so many words —
    // "This will be Rev 0." for a first issue. In bold and on its own line
    // because it is the one fact somebody publishing wants to be sure of.
    auto* willBeLabel = new QLabel(willBe, this);
    willBeLabel->setObjectName(QStringLiteral("publishWillBeLabel"));
    willBeLabel->setFont(headingFont);

    m_revisionLine = new DocumentRevisionLineFields(changeTypes, this);

    m_noteEdit = new QPlainTextEdit(this);
    m_noteEdit->setObjectName(QStringLiteral("publishNoteEdit"));
    m_noteEdit->setMaximumHeight(90);
    m_noteEdit->setPlaceholderText(noteRequired ? tr("What changed in this revision")
                                                : tr("Optional — what changed"));

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(headingLabel);
    layout->addWidget(explanationLabel);
    layout->addWidget(willBeLabel);
    layout->addSpacing(8);
    layout->addWidget(m_revisionLine);
    layout->addSpacing(8);
    layout->addWidget(new QLabel(noteRequired ? tr("Note (required):") : tr("Note:"), this));
    layout->addWidget(m_noteEdit);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_okButton    = buttons->button(QDialogButtonBox::Ok);
    m_okButton->setText(tr("Publish"));
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_noteEdit, &QPlainTextEdit::textChanged, this,
            &DocumentPublishDialog::updateOkState);
    connect(m_revisionLine, &DocumentRevisionLineFields::changed, this,
            &DocumentPublishDialog::updateOkState);

    updateOkState();
    // §2.4. A Collection page's dialog asks one question and stays small;
    // a manual's lists every page the revision covers, so it gets the room.
    if (noteRequired) {
        DocumentWidgetState::rememberSize(this, QStringLiteral("publishRevision"));
    } else {
        resize(520, 260);
    }
}

void DocumentPublishDialog::updateOkState()
{
    // §6.2: a manual revision needs a note. §3.2 of the register spec: every
    // revision needs a change type and an effective date — "Publish stays
    // disabled until chosen". The publishers refuse all three as well; this
    // is so nobody is told off after filling the dialog in.
    const bool noteGiven = !m_noteRequired || !m_noteEdit->toPlainText().trimmed().isEmpty();
    m_okButton->setEnabled(noteGiven && m_revisionLine->isComplete());
}

void DocumentPublishDialog::buildChangeList(
    const QList<DocumentPublisher::PendingChange>& changes)
{
    auto* list = new QListWidget(this);
    list->setObjectName(QStringLiteral("publishChangeList"));
    list->setSelectionMode(QAbstractItemView::NoSelection);

    for (const DocumentPublisher::PendingChange& change : changes) {
        auto* item = new QListWidgetItem(list);

        auto* label = new QLabel(
            QStringLiteral("%1  —  %2").arg(change.title, describe(change.kind)), list);

        // document-history-spec.md §4.1: the same Compare with published,
        // against each page the revision covers — the moment somebody is
        // deciding whether to issue it is the moment they want to see what
        // it says now.
        //
        // Only for a changed page: a new one has nothing published to
        // compare against, and a withdrawal publishes the text unaltered.
        auto* compare = new QPushButton(tr("Compare"), list);
        compare->setObjectName(QStringLiteral("comparePendingChangeButton"));
        compare->setVisible(change.kind == DocumentPublisher::PendingChange::Kind::Changed);
        const QString pageId = change.pageId;
        connect(compare, &QPushButton::clicked, this,
                [this, pageId] { emit compareRequested(pageId); });

        auto* row       = new QWidget(list);
        auto* rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        rowLayout->addWidget(label, 1);
        rowLayout->addWidget(compare);

        item->setSizeHint(row->sizeHint());
        list->setItemWidget(item, row);
    }

    // Above the note, because what is being published is what the note is
    // about: somebody writing the note wants the list in front of them.
    auto* boxLayout = qobject_cast<QVBoxLayout*>(layout());
    boxLayout->insertWidget(2, new QLabel(tr("This revision covers:"), this));
    boxLayout->insertWidget(3, list);
}

namespace {

// §3.2, word for word: "This will be Rev 0." for a first issue — and the
// same sentence for every other, because the number it is about to create is
// the one fact somebody publishing needs to be sure of.
QString willBeSentence(int nextNumber)
{
    return DocumentPublishDialog::tr("This will be %1.")
        .arg(DocumentRevisionLine::label(nextNumber));
}

} // namespace

DocumentPublishDialog* DocumentPublishDialog::forPage(const QString&           pageTitle,
                                                      int                      nextNumber,
                                                      const QList<LookupItem>& changeTypes,
                                                      QWidget*                 parent)
{
    return new DocumentPublishDialog(
        tr("Publish page"),
        tr("'%1' will be published. The version it replaces is kept.").arg(pageTitle),
        willBeSentence(nextNumber), changeTypes,
        /*noteRequired=*/false, parent);
}

DocumentPublishDialog* DocumentPublishDialog::forManual(
    const QString& spaceName, int nextNumber, const QList<LookupItem>& changeTypes,
    const QList<DocumentPublisher::PendingChange>& changes, QWidget* parent)
{
    auto* dialog = new DocumentPublishDialog(
        tr("Publish revision"),
        tr("%1 will be published. Sections that have not changed keep the revision "
           "they are at.")
            .arg(spaceName),
        willBeSentence(nextNumber), changeTypes,
        /*noteRequired=*/true, parent);

    dialog->buildChangeList(changes);
    return dialog;
}

DocumentPublishDialog* DocumentPublishDialog::forFile(const QString&           documentName,
                                                      int                      nextNumber,
                                                      const QList<LookupItem>& changeTypes,
                                                      QWidget*                 parent)
{
    // §3.2 gave the File document's Publish… the same two fields as the other
    // two, because a drawing is a controlled document and its revisions go in
    // the same table.
    return new DocumentPublishDialog(
        tr("Publish file"),
        tr("The newest uploaded version of '%1' will become its current revision. "
           "Earlier versions are kept.")
            .arg(documentName),
        willBeSentence(nextNumber), changeTypes,
        /*noteRequired=*/false, parent);
}

QString DocumentPublishDialog::note() const
{
    return m_noteEdit->toPlainText().trimmed();
}

DocumentRevisionControl DocumentPublishDialog::control() const
{
    return m_revisionLine->control();
}
