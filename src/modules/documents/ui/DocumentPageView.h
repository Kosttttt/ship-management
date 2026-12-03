#pragma once

#include "modules/documents/domain/DocumentPage.h"
#include "modules/documents/domain/DocumentSpace.h"

#include <QString>
#include <QStringList>
#include <QWidget>

class DocumentAttachmentPanel;
class DocumentAttachmentRepository;
class DocumentImageStore;
class DocumentPageEditor;
class DocumentRichEdit;
class QFrame;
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
    DocumentPageView(DocumentImageStore& images, DocumentAttachmentRepository& attachments,
                     QWidget* parent = nullptr);

    // The Attachments list under the content (§1.1 of
    // document-attachments-search-spec.md). Exposed so the screen can wire
    // its buttons and reload it, the same way it drives the tree panel.
    DocumentAttachmentPanel* attachmentPanel() const { return m_attachments; }

    // Shows one page. `trail` is the breadcrumb, ancestors first, ending with
    // this page's own title. `editable` greys Edit for a space this
    // installation may only read (§4.3).
    void showPage(const DocumentPageState& state, const DocumentSpace& space,
                  const QStringList& trail, bool editable);

    // Back to nothing — no space or page selected.
    void showNothing(const QString& message);

    bool isEditing() const;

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

    // The "This page has unpublished changes" bar, with Continue editing and
    // Discard draft (§5).
    QFrame*      m_draftBar        = nullptr;
    QLabel*      m_draftBarLabel   = nullptr;
    QPushButton* m_continueButton  = nullptr;
    QPushButton* m_compareButton   = nullptr;
    QPushButton* m_discardButton   = nullptr;

    // Page 0 reads, page 1 edits. A stack rather than hiding widgets, so
    // there is never a moment when both are visible.
    QStackedWidget*        m_stack   = nullptr;
    DocumentRichEdit*   m_reader     = nullptr;
    DocumentPageEditor* m_editorPage = nullptr;

    // Under the page, in a splitter: a manual page can have four forms on
    // it or none, and how much room they get is the reader's business.
    DocumentAttachmentPanel* m_attachments = nullptr;

    DocumentPageState m_state;
    DocumentSpace     m_space;
    bool              m_editable = false;
};
