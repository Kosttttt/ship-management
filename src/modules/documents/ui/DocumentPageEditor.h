#pragma once

#include <QString>
#include <QWidget>

class DocumentEditorToolbar;
class DocumentImageStore;
class DocumentRichEdit;

// The writing side of a page: the rich-text editor and its toolbar
// (documents-editor-redesign-spec.md §2, §3).
//
// **The title is no longer here** (§2, §7). It was a box at the top of this
// widget, reachable only after pressing Edit; it is now part of
// DocumentPageHeader, where it is edited in place and sits beside the status
// and the computed section number — the three things that are *about* the
// page.
//
// **Esc no longer cancels.** There is no edit mode to leave and nothing to
// throw away: the draft saves itself. Ctrl+S stays, as "save now".
//
// It decides nothing. It is handed content, it reports that something
// changed, and when Save was asked for.
class DocumentPageEditor : public QWidget
{
    Q_OBJECT

public:
    DocumentPageEditor(DocumentImageStore& images, QWidget* parent = nullptr);

    // Opens on this content and puts the cursor in the text. Does **not**
    // report a change: opening a page is not editing it.
    void startFrom(const QString& content);

    QString content() const;

    // The text widget itself, for §7's outline to read the headings out of
    // and to scroll. Exposed rather than wrapped: the outline needs a live
    // document and a cursor, which is the widget, and five forwarding
    // methods would say less.
    DocumentRichEdit* editor() const { return m_editor; }

    // Its toolbar, for the contextual table bar — §3 of the polish round
    // asks whether that bar returns inside reading mode, and a test must be
    // able to look.
    DocumentEditorToolbar* toolbar() const { return m_toolbar; }

    // §3 of documents-polish-before-import-spec.md: in reading mode the
    // icon toolbar and the table bar go, and the text is centred and set
    // larger. Typing still works — §3 says editing is not disabled, only
    // the furniture is.
    void setReadingMode(bool on);
    bool isReadingMode() const { return m_readingMode; }

    // Whether anything has been typed since startFrom() — compared against
    // what the editor opened on rather than tracked with a flag, so text that
    // was typed and then undone counts as no change.
    bool hasUnsavedEdits() const;

signals:
    // Something was typed. Autosave counts the three seconds from here.
    void contentChanged();

    // Ctrl+S.
    void saveRequested();

protected:
    // Ctrl+S reaches this by ordinary propagation from the text editor, which
    // does not handle it — so it works even in a test with no window on
    // screen, where a button's shortcut would not.
    void keyPressEvent(QKeyEvent* event) override;

private:
    DocumentRichEdit*      m_editor  = nullptr;
    DocumentEditorToolbar* m_toolbar = nullptr;

    // §3: reading mode is on, so the table bar must stay hidden even when
    // the cursor enters a table.
    bool m_readingMode = false;

    // What startFrom() opened on, for hasUnsavedEdits().
    QString m_openedContent;

    // True while startFrom() is running, so the editor's own
    // textChanged — which setHtml() fires — is not reported as the reader
    // typing. Without it, opening any page would start the autosave clock.
    bool m_opening = false;
};
