#pragma once

#include <QObject>
#include <QString>

class DocumentAutosave;
class DocumentPageEditor;
class DocumentPageHeader;
class DocumentPageToolbar;
class QWidget;

// **The saving half of the page view** — the *when* of writing a draft, and
// what to ask the reader when writing fails
// (`docs/documents-editor-redesign-spec.md` §2).
//
// Split out of DocumentPageView, which reached 365 lines, for the reason
// `CLAUDE.md` §9 gives and §11 of the spec repeats: a file past ~300 lines
// moves a self-contained piece into a small helper in the same layer, and
// "autosave" is one of the seams the spec names. What came here is everything
// that answers *has this been written, and what now*:
//
// * the DocumentAutosave clock, and every path that restarts or ends it —
//   typing, renaming the section, Ctrl+S, the Save button, Publish;
// * the status beside the title, which only ever reports autosave's state;
// * the two questions that are asked about unwritten work: "the change could
//   not be saved — keep editing or discard?" and "discard draft?".
//
// What stayed in the view is what the view alone knows: which page the text
// belongs to (§9.2), and that nothing may leave the page without being
// written. This class never names a page; it emits saveNow() and the view
// attaches the page id.
class DocumentPageSaveGuard : public QObject
{
    Q_OBJECT

public:
    // `header`, `toolbar` and `editorPage` are the three widgets whose signals
    // mean "changed" or "save now"; `dialogParent` is what the two questions
    // are parented to, and owns this object.
    DocumentPageSaveGuard(DocumentPageHeader* header, DocumentPageToolbar* toolbar,
                          DocumentPageEditor* editorPage, QWidget* dialogParent);

    // Tests run autosave on a few milliseconds rather than three seconds.
    DocumentAutosave* autosave() const { return m_autosave; }

    // Write now, if anything is outstanding. Synchronous: the screen writes
    // and reports back inside this call.
    void flush();

    // Whether there is text that has not reached the database.
    bool isPending() const;

    // Whether the last attempt to write failed, and why.
    bool    hasFailed() const;
    QString failureReason() const;

    // Whether everything typed has been written — the state that lets the
    // view redraw a page without resetting the editor under the cursor.
    bool isSaved() const;

    // Stop expecting a write: the draft this clock was counting for is gone
    // or no longer this view's business.
    void forget();

    // The screen reports back, so the status beside the title can say what
    // happened.
    void noteSaved();
    void noteFailed(const QString& reason);

    // Puts autosave's own sentence beside the title, red when it failed.
    void showStatus();

    // §3.2's word for what is on screen, set by DocumentPageView from the
    // document it is showing a page of. A member rather than a parameter
    // on each ask(): showPage() is the only way a page gets here, so it
    // cannot go stale.
    void setChildWord(const QString& word) { m_childWord = word; }

    enum class AfterFailure {
        KeepEditing, // The reader wants the work back on screen.
        Discard      // The reader accepted losing it.
    };

    // §2: "If a save fails ... leaving the page then asks Keep editing /
    // Discard these changes — never loses work silently."
    AfterFailure askAfterFailedSave();

    // §2's ⋯ → Discard draft…. Returns true when the reader said yes, and
    // forgets the pending write before returning, because the draft is about
    // to stop existing and must not be written back a moment later.
    bool askDiscardDraft();

signals:
    // Write the draft now. The view adds the page id and the text.
    void saveNow();

    // Publish, with the draft already written — publishing a draft that has
    // three seconds left on the clock would publish the previous text.
    void publishRequested();
    void publishRevisionRequested();

private:
    DocumentAutosave* m_autosave     = nullptr;
    DocumentPageHeader* m_header     = nullptr;
    QWidget*            m_dialogParent = nullptr;

    // §3.2's word for what is on screen; see setChildWord().
    QString             m_childWord    = QStringLiteral("page");
};
