#pragma once

#include "modules/documents/domain/DocumentPage.h"
#include "modules/documents/domain/DocumentSpace.h"
#include "modules/documents/ui/DocumentLibraryNode.h"

#include <QString>

class DocumentAttachmentPanel;
class DocumentDetailView;
class DocumentFilePublisher;
class DocumentLibraryTree;
class DocumentPageRepository;
class DocumentPageStatus;
class DocumentSpaceRepository;
class QWidget;

// **What the middle and right columns show for whatever is selected in the
// tree** (document-library-spec.md §5): a page with its attachments, a File
// document, or a folder.
//
// Split from DocumentsWidget for size (CLAUDE.md §9), along the seam §5
// itself draws: the screen owns the columns and what each button *does*, and
// this owns the one question "what is selected, and what should therefore be
// on screen" — which is asked again after every single write.
//
// It keeps the answer to that question (which document, which page) because
// everything else on the screen needs it and nothing else is entitled to
// decide it. It decides no rule: whether a library may be edited is the
// repository's answer, and what a page's state is, is DocumentPageStatus's.
class DocumentDetailPresenter
{
public:
    DocumentDetailPresenter(DocumentSpaceRepository& spaces, DocumentPageRepository& pages,
                            DocumentPageStatus& status, DocumentFilePublisher& filePublisher,
                            DocumentLibraryTree* tree, DocumentDetailView* detail,
                            DocumentAttachmentPanel* attachments, QWidget* dialogParent);

    // Something else is selected in the tree. Records what, then redraws.
    void selected(const DocumentLibraryNode& node);

    // Re-reads what is selected and redraws both columns. Called after
    // anything that could have changed them, rather than each caller working
    // out what to refresh.
    void refresh();

    // The document the selection is in, and the page when the selection is
    // one — what the screen's buttons act on.
    DocumentSpace document() const { return m_document; }
    QString       pageId() const { return m_pageId; }

    // The selected page's state, so History and Compare ask the same
    // question of the same page the screen is showing.
    bool currentState(DocumentPageState* state);

private:
    // The three things the middle column can be, one function each.
    void showFolder(const DocumentLibraryNode& node);
    void showFile();
    void showPage();

    DocumentSpaceRepository& m_spaces;
    DocumentPageRepository&  m_pages;
    DocumentPageStatus&      m_status;
    DocumentFilePublisher&   m_filePublisher;

    DocumentLibraryTree*     m_tree        = nullptr;
    DocumentDetailView*      m_detail      = nullptr;
    DocumentAttachmentPanel* m_attachments = nullptr;
    QWidget*                 m_parent      = nullptr;

    DocumentSpace m_document;
    QString       m_pageId;
};
