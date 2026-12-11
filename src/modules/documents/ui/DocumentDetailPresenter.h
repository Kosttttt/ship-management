#pragma once

#include "modules/documents/domain/DocumentPage.h"
#include "modules/documents/domain/DocumentSpace.h"
#include "modules/documents/ui/DocumentLibraryNode.h"
#include "modules/documents/data/DocumentRegisterReader.h"
#include "modules/documents/ui/DocumentRevisionLines.h"
#include "modules/documents/ui/DocumentOverviewView.h"

#include <QList>
#include <functional>
#include <QString>

class DocumentAttachmentPanel;
class DocumentDetailView;
class DocumentFilePublisher;
class DocumentLibraryTree;
class DocumentPageRepository;
class DocumentPageStatus;
class DocumentRevisionStore;
class LookupItemRepository;
class DocumentSpaceRepository;
class QWidget;

// **What the middle and right columns show for whatever is selected in the
// tree** (document-library-spec.md §5, documents-discoverability-spec.md §5,
// §6): a page with its attachments, a File document, a folder's contents, a
// document's table of contents, or an empty library.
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
                            DocumentRevisionStore& revisions, LookupItemRepository& lookups,
                            DocumentRegisterReader& registerReader, DocumentLibraryTree* tree,
                            DocumentDetailView*      detail,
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

    // **Told whenever the selected document changes**
    // (documents-editor-fixes-spec.md §3.2). The action classes that ask
    // and report in the document's own words have no space to hand, and
    // this is the one place that knows a different document is on screen.
    // A callback rather than pointers to them: the presenter arranges the
    // middle column and has no business owning the screen's buttons.
    void setOnDocumentChanged(std::function<void(SpaceKind)> hook)
    {
        m_onDocumentChanged = std::move(hook);
    }
    QString       pageId() const { return m_pageId; }

    // The selected page's state, so History and Compare ask the same
    // question of the same page the screen is showing.
    bool currentState(DocumentPageState* state);

private:
    // What the middle column can be, one function each.
    void showFolder(const DocumentLibraryNode& node);
    void showDocument();
    void showFile();
    void showPage();

    // §2's "Publish Rev N": the number the button says it will create.
    QString publishLabelFor(const DocumentPageState& state);

    // §6: the right column is a page's attachments. For anything else it
    // becomes a strip saying why, rather than disappearing — which is what
    // left the developer with no way to bring it back (§1).
    void updateAttachments(const DocumentLibraryNode& node);

    // The folder's contents and the document's table of contents, built from
    // what the tree has already loaded, so neither costs a query (§5).
    QList<DocumentOverviewEntry> entriesInFolder(const QString& folderId) const;
    QList<DocumentOverviewEntry> sectionsOf(const QString& documentId) const;

    DocumentSpaceRepository& m_spaces;
    DocumentPageRepository&  m_pages;
    DocumentPageStatus&      m_status;
    DocumentFilePublisher&   m_filePublisher;
    DocumentRevisionStore&   m_revisions;

    // §3.2: the one place the revision line is composed, so the page header,
    // the overview and the file view cannot word it differently.
    DocumentRevisionLines    m_revisionLines;

    // §3.6, §3.3: the status and the next-review date the middle column
    // shows, read through exactly the same code as the register's.
    DocumentRegisterReader&  m_register;

    DocumentLibraryTree*     m_tree        = nullptr;
    DocumentDetailView*      m_detail      = nullptr;
    DocumentAttachmentPanel* m_attachments = nullptr;
    QWidget*                 m_parent      = nullptr;

    DocumentSpace m_document;
    QString       m_pageId;

    // §3.2; see setOnDocumentChanged().
    std::function<void(SpaceKind)> m_onDocumentChanged;
};
