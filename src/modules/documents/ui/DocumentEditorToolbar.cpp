#include "modules/documents/ui/DocumentEditorToolbar.h"

#include "modules/documents/ui/DocumentBoxes.h"
#include "modules/documents/ui/DocumentEditorIcons.h"
#include "modules/documents/ui/DocumentInsertActions.h"
#include "modules/documents/ui/DocumentParagraphStyles.h"
#include "modules/documents/ui/DocumentRichEdit.h"
#include "modules/documents/ui/DocumentTableTools.h"
#include "widgets/IconToolbar.h"

#include <QAction>
#include <QComboBox>
#include <QMenu>
#include <QSignalBlocker>
#include <QTextCursor>
#include <QTextList>

using Style = DocumentParagraphStyles::Style;

DocumentEditorToolbar::DocumentEditorToolbar(DocumentRichEdit* editor, QWidget* parent)
    : QObject(parent)
    , m_editor(editor)
{
    m_bar = new IconToolbar(parent);
    m_bar->setObjectName(QStringLiteral("documentEditorToolbar"));

    m_inserts = std::make_unique<DocumentInsertActions>(m_editor, m_bar);

    // §3's contextual table tools, built before the Insert group so that
    // inserting a table can leave the cursor in it and the bar appear at once.
    m_tables = new DocumentTableTools(m_editor, parent);

    buildHistoryGroup();
    buildStyleGroup();
    buildTextGroup();
    buildListGroup();
    buildInsertGroup();
    buildBoxGroup();

    connect(m_editor, &QTextEdit::currentCharFormatChanged, this,
            [this](const QTextCharFormat&) { followCursor(); });
    connect(m_editor, &QTextEdit::cursorPositionChanged, this,
            &DocumentEditorToolbar::followCursor);

    followCursor();
}

// Out of line, and not in the header: std::unique_ptr cannot destroy a
// DocumentInsertActions until that class is complete, which it is here.
DocumentEditorToolbar::~DocumentEditorToolbar() = default;

QWidget* DocumentEditorToolbar::bar() const
{
    return m_bar;
}

QWidget* DocumentEditorToolbar::tableBar() const
{
    return m_tables->bar();
}

QAction* DocumentEditorToolbar::makeAction(const QIcon& icon, const QString& text,
                                           const QString&      objectName,
                                           const QKeySequence& shortcut)
{
    auto* action = new QAction(icon, text, this);
    action->setObjectName(objectName);

    // §3: "each with a tooltip naming the shortcut". The name and the keys
    // together, because an icon alone says neither.
    action->setToolTip(shortcut.isEmpty()
                           ? text
                           : QStringLiteral("%1 (%2)").arg(text, shortcut.toString(
                                                                     QKeySequence::NativeText)));
    if (!shortcut.isEmpty()) {
        action->setShortcut(shortcut);

        // The shortcut must work while the cursor is in the editor, which is
        // where it always is. WidgetWithChildrenShortcut rather than
        // ApplicationShortcut: Ctrl+B belongs to this editor, not to the
        // whole window, and two editors in one window would otherwise clash.
        action->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        m_editor->addAction(action);
    }
    return action;
}

void DocumentEditorToolbar::buildHistoryGroup()
{
    QAction* undo = makeAction(DocumentEditorIcons::undo(), tr("Undo"),
                               QStringLiteral("undoAction"), QKeySequence::Undo);
    QAction* redo = makeAction(DocumentEditorIcons::redo(), tr("Redo"),
                               QStringLiteral("redoAction"), QKeySequence::Redo);

    connect(undo, &QAction::triggered, m_editor, &QTextEdit::undo);
    connect(redo, &QAction::triggered, m_editor, &QTextEdit::redo);

    // Greyed when there is nothing to undo, which is what every other
    // application does and what tells a reader the editor has a history at
    // all.
    undo->setEnabled(false);
    redo->setEnabled(false);
    connect(m_editor, &QTextEdit::undoAvailable, undo, &QAction::setEnabled);
    connect(m_editor, &QTextEdit::redoAvailable, redo, &QAction::setEnabled);

    m_bar->addGroup(tr("History"), {undo, redo});
}

void DocumentEditorToolbar::buildStyleGroup()
{
    m_style = new QComboBox(m_bar);
    m_style->setObjectName(QStringLiteral("paragraphStyleCombo"));
    m_style->addItems(DocumentParagraphStyles::names());
    m_style->setToolTip(tr("Paragraph style (Ctrl+Alt+0 Normal, Ctrl+Alt+1–3 headings)"));

    connect(m_style, &QComboBox::activated, this, [this](int index) {
        DocumentParagraphStyles::apply(m_editor, static_cast<Style>(index));
    });

    // §3's shortcuts. One action per style, which is also the group's menu
    // form when the bar is too narrow for the drop-down — a QComboBox cannot
    // go into a QMenu.
    QList<QAction*> styles;
    const struct {
        Style        style;
        const char*  name;
        QKeySequence keys;
    } entries[] = {
        {Style::Normal, "Normal", QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_0)},
        {Style::Heading1, "Heading 1", QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_1)},
        {Style::Heading2, "Heading 2", QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_2)},
        {Style::Heading3, "Heading 3", QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_3)},
        {Style::Caption, "Caption", QKeySequence()},
    };
    for (const auto& entry : entries) {
        const QString objectName =
            QStringLiteral("style%1Action").arg(static_cast<int>(entry.style));
        QAction* action = makeAction(QIcon(), tr(entry.name), objectName, entry.keys);
        const Style style = entry.style;
        connect(action, &QAction::triggered, this,
                [this, style] { DocumentParagraphStyles::apply(m_editor, style); });
        styles.append(action);
    }

    m_bar->addGroup(tr("Style"), styles, m_style);
}

void DocumentEditorToolbar::buildTextGroup()
{
    m_bold = makeAction(DocumentEditorIcons::bold(), tr("Bold"),
                        QStringLiteral("boldAction"), QKeySequence::Bold);
    m_italic = makeAction(DocumentEditorIcons::italic(), tr("Italic"),
                          QStringLiteral("italicAction"), QKeySequence::Italic);
    m_underline = makeAction(DocumentEditorIcons::underline(), tr("Underline"),
                             QStringLiteral("underlineAction"), QKeySequence::Underline);

    // Checkable, so they show the state of the text under the cursor as well
    // as changing it (§3).
    for (QAction* action : {m_bold, m_italic, m_underline}) {
        action->setCheckable(true);
    }

    connect(m_bold, &QAction::triggered, this, [this](bool on) {
        m_editor->setFontWeight(on ? QFont::Bold : QFont::Normal);
    });
    connect(m_italic, &QAction::triggered, this,
            [this](bool on) { m_editor->setFontItalic(on); });
    connect(m_underline, &QAction::triggered, this,
            [this](bool on) { m_editor->setFontUnderline(on); });

    m_bar->addGroup(tr("Text"), {m_bold, m_italic, m_underline});
}

void DocumentEditorToolbar::buildListGroup()
{
    QAction* bullets = makeAction(DocumentEditorIcons::bullets(), tr("Bullets"),
                                  QStringLiteral("bulletListAction"));
    QAction* numbers = makeAction(DocumentEditorIcons::numbering(), tr("Numbering"),
                                  QStringLiteral("numberListAction"));

    // §3: "Tab / Shift+Tab in a list". The editor handles those two keys
    // itself, because Tab in a QTextEdit otherwise inserts a tab character;
    // these are the buttons for the same thing.
    QAction* indent = makeAction(DocumentEditorIcons::indent(), tr("Indent"),
                                 QStringLiteral("indentAction"));
    QAction* outdent = makeAction(DocumentEditorIcons::outdent(), tr("Outdent"),
                                  QStringLiteral("outdentAction"));

    connect(bullets, &QAction::triggered, this, [this] {
        m_editor->textCursor().createList(QTextListFormat::ListDisc);
    });
    connect(numbers, &QAction::triggered, this, [this] {
        m_editor->textCursor().createList(QTextListFormat::ListDecimal);
    });
    connect(indent, &QAction::triggered, this, [this] { this->indent(true); });
    connect(outdent, &QAction::triggered, this, [this] { this->indent(false); });

    m_bar->addGroup(tr("Lists"), {bullets, numbers, indent, outdent});
}

void DocumentEditorToolbar::buildInsertGroup()
{
    QAction* table = makeAction(DocumentEditorIcons::table(), tr("Table"),
                                QStringLiteral("insertTableAction"));
    QAction* picture = makeAction(DocumentEditorIcons::picture(), tr("Picture"),
                                  QStringLiteral("insertPictureAction"));
    QAction* link = makeAction(DocumentEditorIcons::link(), tr("Link"),
                               QStringLiteral("insertLinkAction"),
                               QKeySequence(Qt::CTRL | Qt::Key_K));

    connect(table, &QAction::triggered, this, [this] { m_inserts->insertTable(); });
    connect(picture, &QAction::triggered, this, [this] { m_inserts->insertPicture(); });
    connect(link, &QAction::triggered, this, [this] { m_inserts->insertLink(); });

    m_bar->addGroup(tr("Insert"), {table, picture, link});
}

void DocumentEditorToolbar::buildBoxGroup()
{
    const struct {
        DocumentBoxes::Kind kind;
        QIcon               icon;
    } boxes[] = {
        {DocumentBoxes::Kind::Warning, DocumentEditorIcons::warningBox()},
        {DocumentBoxes::Kind::Caution, DocumentEditorIcons::cautionBox()},
        {DocumentBoxes::Kind::Note, DocumentEditorIcons::noteBox()},
    };

    QList<QAction*> actions;
    for (const auto& box : boxes) {
        const QString objectName =
            QStringLiteral("insert%1BoxAction").arg(DocumentBoxes::label(box.kind));
        QAction* action = makeAction(box.icon, DocumentBoxes::label(box.kind), objectName);
        const DocumentBoxes::Kind kind = box.kind;
        connect(action, &QAction::triggered, this,
                [this, kind] { DocumentBoxes::insert(m_editor, kind); });
        actions.append(action);
    }

    m_bar->addGroup(tr("Boxes"), actions);
}

void DocumentEditorToolbar::indent(bool rightwards)
{
    QTextCursor cursor = m_editor->textCursor();

    // Inside a list, indenting moves the item a level in or out; outside one
    // it moves the paragraph's own margin. Both are what Tab does in a word
    // processor, and the difference is invisible to the reader.
    if (QTextList* list = cursor.currentList()) {
        QTextListFormat format = list->format();
        format.setIndent(qMax(1, format.indent() + (rightwards ? 1 : -1)));
        list->setFormat(format);
        return;
    }

    QTextBlockFormat format = cursor.blockFormat();
    format.setIndent(qMax(0, format.indent() + (rightwards ? 1 : -1)));
    cursor.setBlockFormat(format);
}

void DocumentEditorToolbar::followCursor()
{
    const QTextCharFormat format = m_editor->currentCharFormat();

    m_bold->setChecked(format.fontWeight() >= QFont::DemiBold);
    m_italic->setChecked(format.fontItalic());
    m_underline->setChecked(format.fontUnderline());

    // §3: "the style drop-down shows the current paragraph's style". Asked of
    // DocumentParagraphStyles, which is also what applied it — so the two
    // cannot drift apart, which is how the old size-ratio guess went wrong.
    const QSignalBlocker blocker(m_style);
    m_style->setCurrentIndex(
        static_cast<int>(DocumentParagraphStyles::styleAt(m_editor->textCursor())));
}
