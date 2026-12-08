#pragma once

#include <QKeySequence>
#include <QObject>

#include <memory>

class DocumentInsertActions;
class DocumentRichEdit;
class DocumentTableTools;
class IconToolbar;
class QAction;
class QComboBox;
class QWidget;

// **The editor's toolbar** (documents-editor-redesign-spec.md §3).
//
//     ↶ ↷ │ Heading 2 ▾ │ B I U │ • 1. ⇥ ⇤ │ ▦ 🖼 🔗 │ ⚠ ⚠ ⓘ │ »
//
// Six groups, each item an icon with a tooltip naming its shortcut. What the
// developer said of the toolbar this replaces: the editor's tools are *"not
// user-friendly or intuitive"*. What was actually wrong with it:
//
// * the items were words — "B", "• List", "+Row", "Picture…" — in one
//   undivided row, so nothing was grouped and nothing was recognisable at a
//   glance;
// * four table buttons sat there permanently and did nothing unless the
//   cursor happened to be in a table (§3 retires them; DocumentTableTools
//   shows them only when they apply);
// * only Ctrl+S existed as a shortcut, and no tooltip mentioned any;
// * a narrow column simply clipped the right-hand end of the row.
//
// The parts beside it (`CLAUDE.md` §9): IconToolbar is the row and its `»`
// overflow (in `src/widgets/`, per §11, so the next module need not write it
// again), DocumentParagraphStyles decides what a style is and which one the
// cursor is in, DocumentBoxes the three warning boxes, DocumentTableTools the
// contextual table bar, TableGridPicker the 8×8 size picker,
// DocumentInsertActions the three Insert commands. This class
// assembles them and owns nothing but the wiring.
class DocumentEditorToolbar : public QObject
{
    Q_OBJECT

public:
    // `editor` is what every action acts on; `parent` owns the bar.
    DocumentEditorToolbar(DocumentRichEdit* editor, QWidget* parent);
    ~DocumentEditorToolbar() override;

    // The row itself, to put above the editor.
    QWidget* bar() const;

    // §3's contextual table bar, to put under the row.
    QWidget* tableBar() const;

    // Exposed so the editor page can offer the same items on right-click.
    DocumentTableTools* tableTools() const { return m_tables; }

private:
    void buildHistoryGroup();
    void buildStyleGroup();
    void buildTextGroup();
    void buildListGroup();
    void buildInsertGroup();
    void buildBoxGroup();

    void indent(bool rightwards);

    // Keeps the style box and the bold/italic/underline buttons showing what
    // the text under the cursor actually is, rather than what was last
    // clicked (§3: "Buttons show their state").
    void followCursor();

    // One action, with its icon, its tooltip and its shortcut — because §3
    // asks for all three on every item and a helper is the only way to be
    // sure none is forgotten.
    QAction* makeAction(const QIcon& icon, const QString& text, const QString& objectName,
                        const QKeySequence& shortcut = QKeySequence());

    DocumentRichEdit*   m_editor = nullptr;
    IconToolbar*        m_bar    = nullptr;

    // Table, Picture and Link. A pointer, not a member by value: it needs
    // m_bar, which does not exist until the constructor body has built it.
    std::unique_ptr<DocumentInsertActions> m_inserts;
    DocumentTableTools* m_tables = nullptr;
    QComboBox*          m_style  = nullptr;

    QAction* m_bold      = nullptr;
    QAction* m_italic    = nullptr;
    QAction* m_underline = nullptr;
};
