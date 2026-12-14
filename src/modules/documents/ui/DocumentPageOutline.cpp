#include "modules/documents/ui/DocumentPageOutline.h"

#include "modules/documents/domain/DocumentNumbering.h"
#include "modules/documents/domain/DocumentWords.h"
#include "modules/documents/ui/DocumentParagraphStyles.h"
#include "modules/documents/ui/DocumentRichEdit.h"
#include "modules/documents/ui/DocumentWidgetState.h"

#include <QLabel>
#include <QListWidget>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

// The key this section's fold is remembered under. One key, not one per
// page: "I do not want the outline" is a decision about the screen, not
// about a page.
const char* const kFoldKey = "outline";

} // namespace

DocumentPageOutline::DocumentPageOutline(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("documentPageOutline"));

    m_heading = new QToolButton(this);
    m_heading->setObjectName(QStringLiteral("outlineFoldButton"));
    m_heading->setCheckable(true);
    m_heading->setAutoRaise(true);
    m_heading->setToolButtonStyle(Qt::ToolButtonTextOnly);

    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("outlineList"));
    m_list->setAlternatingRowColors(false);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    // The outline is a way to somewhere, not a place to sit: no focus
    // rectangle left behind after a click.
    m_list->setFocusPolicy(Qt::NoFocus);

    m_message = new QLabel(this);
    m_message->setObjectName(QStringLiteral("outlineMessage"));
    m_message->setWordWrap(true);
    m_message->setEnabled(false); // said quietly: it is not a problem

    m_body = new QWidget(this);
    auto* bodyLayout = new QVBoxLayout(m_body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->addWidget(m_list);
    bodyLayout->addWidget(m_message);
    bodyLayout->addStretch(1);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_heading);
    layout->addWidget(m_body);

    // clicked, not toggled: setFolded() sets the check state itself, and a
    // toggled connection would then fold the section again on every refresh.
    connect(m_heading, &QToolButton::clicked, this,
            [this](bool folded) { setFoldedByUser(folded); });

    // §7: "clicking one scrolls to it".
    connect(m_list, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        const int row = m_list->row(item);
        if (m_editor == nullptr || row < 0 || row >= m_positions.size()) {
            return;
        }
        QTextCursor to = m_editor->textCursor();
        to.setPosition(m_positions.at(row));
        m_editor->setTextCursor(to);
        m_editor->ensureCursorVisible();
        m_editor->setFocus();
    });

    setFolded(DocumentWidgetState::foldedState(QString::fromLatin1(kFoldKey), false));
}

void DocumentPageOutline::follow(DocumentRichEdit* editor, const QString& pageNumber,
                                 SpaceKind kind)
{
    m_kind = kind;
    if (m_editor != nullptr && m_editor != editor) {
        m_editor->document()->disconnect(this);
        m_editor->disconnect(this);
    }

    m_pageNumber = pageNumber;

    if (m_editor != editor) {
        m_editor = editor;
        if (m_editor != nullptr) {
            // The document is replaced on every page, so the connection is
            // to the editor's current document and is remade here each time
            // a page is opened.
            connect(m_editor->document(), &QTextDocument::contentsChanged, this,
                    &DocumentPageOutline::refresh);
            connect(m_editor, &DocumentRichEdit::cursorPositionChanged, this,
                    &DocumentPageOutline::followCursor);
        }
    }
    refresh();
}

// Nothing is open. In a Manual or a Collection the reader can pick a
// child of it, and the panel says which word to look for; anywhere else
// — the register, a File document, an empty library — there is no such
// word, so it names the step before that instead.
QString DocumentPageOutline::invitation() const
{
    if (m_kind == SpaceKind::Unset) {
        return tr("Open a document to see its headings");
    }
    return tr("Select a %1 to see its headings").arg(DocumentWords::child(m_kind));
}

// Something is open and there is nothing in it to list.
QString DocumentPageOutline::nothingHere() const
{
    if (m_kind == SpaceKind::Unset) {
        return tr("Nothing here has headings yet");
    }
    return tr("This %1 has no headings yet").arg(DocumentWords::child(m_kind));
}

QString DocumentPageOutline::message() const
{
    return m_message->text();
}

void DocumentPageOutline::clear()
{
    m_editor = nullptr;
    m_positions.clear();
    m_list->clear();
    m_list->setVisible(false);

    // §2.7: it empties *and says so*. Left silent, an outline that had just
    // listed a page simply went blank, which reads as a fault rather than as
    // "you are not on a page".
    m_message->setText(invitation());
    m_message->setVisible(true);
    m_heading->setText(tr("%1 On this page")
                           .arg(m_folded ? QStringLiteral("◂") : QStringLiteral("▾")));
}

void DocumentPageOutline::refresh()
{
    m_list->clear();
    m_positions.clear();

    if (m_editor == nullptr) {
        clear();
        return;
    }

    const QTextDocument* document = m_editor->document();
    const QStringList    titles   = DocumentParagraphStyles::headingTitlesIn(document);
    const QStringList    numbers =
        DocumentNumbering::forHeadings(m_pageNumber,
                                       DocumentParagraphStyles::headingLevelsIn(document));
    m_positions = DocumentParagraphStyles::headingPositionsIn(document);

    for (int index = 0; index < titles.size(); ++index) {
        const QString number = index < numbers.size() ? numbers.at(index) : QString();
        m_list->addItem(DocumentNumbering::titleWithNumber(number, titles.at(index)));
    }

    // The count in the heading, so a folded strip still says whether there
    // is anything behind it — the same answer the attachments strip gives.
    m_heading->setText(tr("%1 On this page (%2)")
                           .arg(m_folded ? QStringLiteral("◂") : QStringLiteral("▾"))
                           .arg(titles.size()));
    m_heading->setToolTip(m_folded ? tr("Show the page's headings")
                                   : tr("Hide the page's headings"));

    // Nothing to outline is said rather than shown as an empty box: a page
    // with no headings is normal, and an empty list looks like a fault.
    m_list->setVisible(!titles.isEmpty());
    m_message->setText(titles.isEmpty() ? nothingHere() : QString());
    m_message->setVisible(titles.isEmpty());

    followCursor();
}

void DocumentPageOutline::followCursor()
{
    if (m_editor == nullptr || m_positions.isEmpty()) {
        return;
    }

    // §7: "it follows the cursor while editing" — the heading the cursor is
    // in or under, which is the last one at or before it.
    const int at = m_editor->textCursor().position();
    int       under = -1;
    for (int index = 0; index < m_positions.size(); ++index) {
        if (m_positions.at(index) <= at) {
            under = index;
        }
    }
    m_list->setCurrentRow(under);
}

QStringList DocumentPageOutline::entries() const
{
    QStringList said;
    for (int row = 0; row < m_list->count(); ++row) {
        said.append(m_list->item(row)->text());
    }
    return said;
}

int DocumentPageOutline::currentEntry() const
{
    return m_list->currentRow();
}

void DocumentPageOutline::setFoldedByUser(bool folded)
{
    DocumentWidgetState::setFoldedState(QString::fromLatin1(kFoldKey), folded);
    setFolded(folded);
}

void DocumentPageOutline::setFolded(bool folded)
{
    m_folded = folded;
    m_body->setVisible(!folded);
    m_heading->setChecked(folded);

    const int count = m_list->count();
    m_heading->setText(tr("%1 On this page (%2)")
                           .arg(folded ? QStringLiteral("◂") : QStringLiteral("▾"))
                           .arg(count));
    m_heading->setToolTip(folded ? tr("Show the page's headings")
                                 : tr("Hide the page's headings"));

    emit foldChanged(folded);
}
