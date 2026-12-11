#pragma once

#include <QString>
#include <QWidget>

class DocumentImageStore;
class DocumentPageEditor;
class DocumentRichEdit;
class QStackedWidget;

// **Which of a page's two views is showing** — the editor it is written in,
// or the read-only rendering that serves both Preview and a page the reader
// may not change (documents-editor-redesign-spec.md §2).
//
// Split out of DocumentPageView, which had reached 338 lines
// (documents-editor-fixes-spec.md §4; CLAUDE.md §9's ~300). The seam is a
// real one rather than a convenient line count: the two widgets, the stack
// that swaps them and the question "am I editing or previewing?" are one
// idea, and the rest of DocumentPageView is about *which page* is open and
// about not losing work when it closes. Nothing outside here now needs to
// know that there are two widgets at all, or in what order they sit in a
// stack.
//
// **Reading is a read-only editor rather than a label**, so pictures, tables
// and boxes render exactly as they do while being written — which is what
// makes Preview worth trusting (§2).
class DocumentPageStack : public QWidget
{
    Q_OBJECT

public:
    explicit DocumentPageStack(DocumentImageStore& images, QWidget* parent = nullptr);

    // Opens the editor on a page's draft, or on its published words when it
    // has no draft, or empty when it has neither.
    void editOn(const QString& content);

    // Shows `html` read-only: a page the reader may not change.
    void read(const QString& html);

    // Nothing open.
    void clear();

    // §2: Preview is the reading view over what has just been written. The
    // caller saves the draft first — what the crew will see is what has been
    // written.
    void showPreview(const QString& content);
    void backToEditing();
    bool isPreviewing() const { return m_previewing; }

    // Opening a page is never a preview of it, whatever the last one left
    // behind. The view itself is then set by editOn() or read(), so this
    // only forgets the state and never swaps what is on screen — a redraw
    // after a save must not move the reader off the page.
    void notPreviewing() { m_previewing = false; }

    // documents-editor-fixes-spec.md §3.1: the page's number, which the
    // numbers drawn beside its headings continue from. Both views get it,
    // because Preview and the reading view must show the same numbers as
    // the editor.
    void setPageNumber(const QString& number);

    // What is being written, for the draft and for Preview.
    QString content() const;

    bool isEditing() const;

    // The view that is on screen, which is what the outline follows and what
    // a screenshot shows.
    DocumentRichEdit* currentEditor() const;

    // The editor, for the content being written and for the page number the
    // heading numbers continue from.
    DocumentPageEditor* editorPage() const { return m_editorPage; }

    // The reading view, so the page number reaches it too: Preview must show
    // the same numbers as the editor.
    DocumentRichEdit* reader() const { return m_reader; }

private:
    QStackedWidget*     m_stack      = nullptr;
    DocumentRichEdit*   m_reader     = nullptr;
    DocumentPageEditor* m_editorPage = nullptr;

    // Preview is not the same state as "may not be edited", even though both
    // show the reading view: only one of them has a way back.
    bool m_previewing = false;
};
