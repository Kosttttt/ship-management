#pragma once

#include "modules/documents/domain/DocumentPage.h"
#include "modules/documents/domain/DocumentSpace.h"

#include <QString>
#include <QStringList>
#include <QWidget>

class DocumentAutosave;
class DocumentImageStore;
class DocumentPageStack;
class DocumentPageHeader;
class DocumentPageSaveGuard;
class DocumentReferenceCopier;
class DocumentPageToolbar;
class DocumentRichEdit;
class DocumentTrailLabel;
class QLabel;

// The middle column of the Documents screen: the page, being written or being
// read (documents-editor-redesign-spec.md §1, §2, §7).
//
// **There is no edit mode.** A page this installation may change opens in the
// editor and saves itself; a page it may not opens in the reading view. That
// is the whole of §2, and it is what fixes §9.2 — the developer typed in a
// section, clicked another, and lost the change, because the old view threw
// the editor's contents away whenever it was told to show a different page.
//
// The pieces beside it (`CLAUDE.md` §9): DocumentPageHeader is the top of the
// page, DocumentPageToolbar the row of actions, DocumentPageEditor the editor
// and its toolbar, DocumentPageSaveGuard the *when* of saving and the two
// questions asked about work that has not been written. This class joins
// them and owns one rule of its own — **nothing leaves this page without its
// text being written** — because that rule is about the moment of leaving,
// which only this class sees.
class DocumentPageView : public QWidget
{
    Q_OBJECT

public:
    explicit DocumentPageView(DocumentImageStore& images, QWidget* parent = nullptr);
    ~DocumentPageView() override;

    // Shows one page. Writes the page that was open first, if it had anything
    // outstanding (§2). `numberPrefix` is §4's computed section number.
    void showPage(const DocumentPageState& state, const DocumentSpace& space,
                  const QString& revisionLine, const QStringList& trail, bool editable,
                  const QString& numberPrefix = QString(),
                  const QString& publishLabel = QString());

    // Back to nothing — no document or page selected. Writes first, the same
    // way.
    void showNothing(const QString& message);

    // **Write now**, if anything is outstanding: what the window calls on its
    // way out, and the screen before switching module, switching library or
    // publishing (§2).
    void flushPendingSave();

    // Whether there is text that has not reached the database.
    bool hasPendingSave() const;

    // The screen reports back, so the status beside the title can say what
    // happened (§2).
    void noteSaveSucceeded();
    void noteSaveFailed(const QString& reason);

    // Whether the page is open for writing, which is simply whether this
    // installation may change it.
    bool isEditing() const;

    // In preview, showing what the crew will see (§2).
    bool isPreviewing() const;

    // Opens with the title selected, for a brand-new section
    // (step4-followups-spec.md §5, kept).
    void startEditingWithTitleSelected();


    // What the editor holds, for the screen to save as the draft.
    QString draftTitle() const;
    QString draftContent() const;

    // The page the editor is on — the one a save belongs to. Carried with the
    // save request rather than read from the screen's selection, because by
    // the time a click on another section reaches this view the screen has
    // already selected the other one.
    QString editingPageId() const;

    // The text widget showing the page right now: the editor when the page
    // can be changed, the read-only view when it cannot. §7's outline
    // follows whichever it is.
    DocumentRichEdit* currentEditor() const;

    // For a test to read the status sentence and the header line without a
    // window.
    QString statusText() const;
    QString headerLine() const;

    // Tests run autosave on a few milliseconds rather than three seconds.
    DocumentAutosave* autosave() const;

    // **Reading mode** (documents-polish-before-import-spec.md §3): the
    // toolbars go and the text is centred and set larger. The header line
    // stays — a reader who cannot see which revision they are reading is
    // worse off than one with a narrow column.
    //
    // §3: "Editing still works in reading mode", so the editor is left
    // editable and autosave carries on. The toolbar comes back when the
    // reader leaves reading mode, not while the cursor is in a table —
    // reading mode is for reading and for typing plain text.
    void setReadingMode(bool on);
    bool isReadingMode() const { return m_readingMode; }

signals:
    // §7: the page on screen changed, so the outline has a new document to
    // follow — or none, when nothing is selected. The number prefix is what
    // §4 continues the heading numbers from.
    // The outline panel follows this editor, numbering its headings from
    // this page number. `kind` is the document the reader is in, so the
    // panel can use its own word for a child of it — Unset where there is
    // no document at all (§3.2).
    void outlineSourceChanged(DocumentRichEdit* editor, const QString& pageNumber,
                              SpaceKind kind);

    // Write this text as this page's draft. The page id is carried so the
    // save cannot land on whatever is selected now (§9.2).
    void draftSaveRequested(const QString& pageId, const QString& title,
                            const QString& content);

    // **A different page is on screen** — which ends one editing session
    // and starts the next (documents-polish-before-import-spec.md §1).
    // Either id may be empty: nothing was open before, or nothing is now.
    //
    // Not emitted for the redraw that follows a save of the same page.
    // That redraw is not a new session, and treating it as one would have
    // every autosave keep a copy of the draft it had just written.
    void editingSessionChanged(const QString& leftPageId, const QString& openedPageId);

    // §3: the Reading mode button was pressed. The screen decides, because
    // the tree and the side panels are its, not this view's.
    void readingModeToggleRequested();

    // §2 of documents-polish-before-import-spec.md: a reference was put on
    // the clipboard. The screen says "Copied" somewhere the reader will
    // see it.
    void referenceCopied(const QString& text);

    // §2's ⋯ → Discard draft…, already confirmed by this view.
    void draftDiscardRequested();

    // §2: a save that keeps failing, and the reader chose to stay with the
    // work rather than lose it. The screen selects that page again.
    void returnToPageRequested(const QString& pageId);

    void publishRequested();
    void publishRevisionRequested();
    void revisionsRequested();
    void historyRequested();
    void compareWithPublishedRequested();

protected:
    // §2: "immediately on ... switching module, ... closing the window".
    // Being taken off screen covers both, and the register replacing this
    // column as well — so there is one place for it rather than a call that
    // the shell and three other screens would each have to remember.
    void hideEvent(QHideEvent* event) override;

private:
    // Everything that must happen before this view stops showing the page it
    // is showing. Returns false when the reader asked to stay with it.
    // The page the text belongs to is this view's to know, not the guard's
    // (§9.2): the guard says "write now", this adds which page and what
    // text. Asked for by the guard's signal and by the destructor, which
    // is the last moment anything can be written.
    void requestDraftSave();

    // §3: hides the toolbars and sets the text wide, from whatever
    // m_readingMode is now.
    void applyReadingMode();

    bool leaveCurrentPage();

    void showPreview();
    void backToEditing();
    void confirmDiscardDraft();

    DocumentImageStore& m_images;

    DocumentTrailLabel* m_breadcrumb = nullptr;
    DocumentPageHeader*  m_header     = nullptr;
    DocumentPageToolbar* m_toolbar    = nullptr;

    // Page 0 reads (and previews), page 1 writes.
    // The editor and the reading view, and which of them is on screen
    // (documents-editor-fixes-spec.md §4).
    DocumentPageStack*  m_views      = nullptr;

    DocumentPageSaveGuard* m_saving = nullptr;

    // §2's Copy reference, offered in the editor, in Preview and in the
    // reading view — which are two widgets between them, both fed from
    // here, because this is where the document and the page's number are
    // known.
    DocumentReferenceCopier* m_references = nullptr;

    // §3: on. Kept so a page opened while reading mode is on opens in it.
    bool m_readingMode = false;

    DocumentPageState m_state;
    DocumentSpace     m_space;
    bool              m_editable   = false;

    // The page the editor is on, kept apart from m_state so that it is still
    // right while m_state is being replaced.
    QString m_editingPageId;
};
