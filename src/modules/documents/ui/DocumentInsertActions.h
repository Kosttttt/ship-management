#pragma once

class DocumentRichEdit;
class IconToolbar;

// **The three Insert commands of the editor toolbar** — Table, Picture, Link
// (`docs/documents-editor-redesign-spec.md` §3).
//
// Split out of DocumentEditorToolbar, which reached 375 lines with them in
// it, for the reason `CLAUDE.md` §9 gives: a file over ~300 lines moves a
// self-contained piece into a small helper in the same layer. These three are
// that piece. Each one opens something — a grid picker, a file dialog, a text
// prompt — and then writes into the document; the rest of the toolbar only
// builds buttons and follows the cursor. §11 of the spec asks for the same
// split in the same words: "split along the seams named here ... so no file
// passes ~300 lines."
//
// Not a QObject: it emits nothing and nothing owns it but the toolbar, which
// holds it by value.
class DocumentInsertActions
{
public:
    // `editor` is what the commands write into; `bar` is the widget dialogs
    // and menus are parented to, and the one that knows where the pressed
    // button is on screen.
    DocumentInsertActions(DocumentRichEdit* editor, IconToolbar* bar);

    // §3's 8×8 grid picker in a menu under the button, then a bordered table
    // with a header row, cursor in the first cell.
    void insertTable();

    // A file dialog offering only the formats this Qt build can read, then
    // the picture stored in the document's own image store.
    void insertPicture();

    // A web address; selected text keeps its words and becomes the link.
    void insertLink();

private:
    DocumentRichEdit* m_editor = nullptr;
    IconToolbar*      m_bar    = nullptr;
};
