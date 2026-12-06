#pragma once

#include "modules/documents/domain/DocumentPage.h"
#include "modules/documents/domain/DocumentSpace.h"

#include <QString>
#include <QStringList>
#include <QWidget>

class DocumentDraftBar;
class DocumentImageStore;
class DocumentPageEditor;
class DocumentRichEdit;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;

// The right-hand side of the Documents screen (document-management-spec.md
// §5): a breadcrumb, the page's revision line, and then the page — read, or
// being edited.
//
// It decides nothing about what may be edited or what publishing means. It
// shows a page, reports that Save was pressed, and leaves the rest to the
// screen that owns it.
class DocumentPageView : public QWidget
{
    Q_OBJECT

public:
    // No attachments repository any more: document-library-spec.md §5 puts
    // the Attachments list in its own column on the right, which the screen
    // owns.
    explicit DocumentPageView(DocumentImageStore& images, QWidget* parent = nullptr);

    // Shows one page. `trail` is the breadcrumb, ancestors first, ending with
    // this page's own title. `editable` greys Edit for a space this
    // installation may only read (§4.3).
    void showPage(const DocumentPageState& state, const DocumentSpace& space,
                  const QString& revisionLine, const QStringList& trail, bool editable);

    // Back to nothing — no space or page selected.
    void showNothing(const QString& message);

    bool isEditing() const;

    // §6: what the Attachments toggle should read and show — the column's own
    // answer, pushed in rather than guessed here.
    void setAttachmentsState(bool shown, int count);

    // What the editor currently holds, for the screen to save as the draft.
    QString draftTitle() const;
    QString draftContent() const;

signals:
    // Save was pressed in the editor: the screen writes the draft.
    void draftSaveRequested();

    // The unpublished-changes bar's Discard draft (§5).
    void draftDiscardRequested();

    // Publish… on a Collection page. A Manual space's pages have no Publish
    // of their own (§6.2), so this is only ever emitted for a Collection.
    void publishRequested();

    // History… — every published revision of this page
    // (document-history-spec.md §2).
    void historyRequested();

    // Compare with published, offered while the page has unpublished changes
    // (document-history-spec.md §4.1).
    void compareWithPublishedRequested();

    // Publish revision… and Revisions… for a Manual space, which
    // documents-layout-spec.md §2.3 moves into this toolbar. The screen
    // routes them: publishing a manual covers every page of the space, so
    // it stays the tree's to carry out.
    void publishRevisionRequested();
    void revisionsRequested();

    // §6: the Attachments toggle above the page was pressed. The column is
    // the screen's, so this only reports the press.
    void attachmentsToggleRequested(bool shown);

private:
    void startEditing();
    void cancelEditing();
    void updateBar();

    DocumentImageStore& m_images;

    QLabel*         m_breadcrumb  = nullptr;
    QLabel*         m_revision    = nullptr;
    QPushButton*    m_editButton  = nullptr;
    QPushButton*    m_historyButton = nullptr;
    QPushButton*    m_publishButton = nullptr;
    QPushButton*    m_publishRevisionButton = nullptr;
    QPushButton*    m_revisionsButton       = nullptr;
    QPushButton*    m_attachmentsButton     = nullptr;

    // The "This section has unpublished changes" strip, with Compare,
    // Continue editing and Discard draft (§5) — its own widget since §6 made
    // this toolbar busier (CLAUDE.md §9).
    DocumentDraftBar* m_draftBar = nullptr;

    // Page 0 reads, page 1 edits. A stack rather than hiding widgets, so
    // there is never a moment when both are visible.
    QStackedWidget*        m_stack   = nullptr;
    DocumentRichEdit*   m_reader     = nullptr;
    DocumentPageEditor* m_editorPage = nullptr;

    DocumentPageState m_state;
    DocumentSpace     m_space;
    bool              m_editable = false;
};
