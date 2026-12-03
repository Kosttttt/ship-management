#pragma once

#include "modules/documents/domain/DocumentPage.h"
#include "modules/documents/domain/DocumentSpace.h"

#include <QString>
#include <QWidget>

#include <memory>

class DocumentAttachmentActions;
class DocumentAttachmentFiles;
class DocumentAttachmentRemovals;
class DocumentAttachmentRepository;
class DocumentAttachmentSets;
class DocumentAttachmentVersions;
class DocumentHistoryActions;
class DocumentHistoryReader;
class DocumentImageStore;
class DocumentPageActions;
class DocumentPageMoves;
class DocumentPageStatus;
class DocumentPageRemovals;
class DocumentPageRepository;
class DocumentPageView;
class DocumentPublisher;
class DocumentRestorer;
class DocumentRevisionStore;
class DocumentSearchNavigation;
class DocumentSearchPanel;
class DocumentSearchQuery;
class DocumentSpacePanel;
class DocumentSpaceRepository;
class DocumentTreePanel;

// The Documents screen (document-management-spec.md §5): spaces and the page
// tree on the left, the page on the right.
//
// It owns nothing but the three panels and the wiring between them — which
// space is chosen, which page, and what Save means. Every rule it needs is
// asked of the repositories rather than kept here (CLAUDE.md §4 rule 3).
class DocumentsWidget : public QWidget
{
    Q_OBJECT

public:
    DocumentsWidget(DocumentSpaceRepository& spaces, DocumentPageRepository& pages,
                    DocumentPageMoves& moves, DocumentPageRemovals& removals,
                    DocumentRevisionStore& revisions, DocumentPublisher& publisher,
                    DocumentHistoryReader& history, DocumentRestorer& restorer,
                    DocumentImageStore& images, DocumentAttachmentRepository& attachments,
                    DocumentAttachmentVersions& attachmentVersions,
                    DocumentAttachmentRemovals& attachmentRemovals,
                    DocumentAttachmentSets& attachmentSets, DocumentAttachmentFiles& files,
                    DocumentSearchQuery& search, DocumentPageStatus& status,
                    QWidget* parent = nullptr);

    // Out of line because m_historyActions holds a type this header only
    // names.
    ~DocumentsWidget() override;

    // The search box the module contributed to the window header
    // (documents-layout-spec.md §2.2). Given rather than owned, because the
    // box is not on this screen any more — but what a result means still is.
    void useSearchPanel(DocumentSearchPanel* panel);

private:
    void spaceChanged(const QString& spaceId);
    void pageChanged(const QString& pageId);

    // Re-reads the selected page and redraws the right-hand side. Called
    // after anything that could have changed it, rather than each caller
    // working out what to refresh.
    void refreshPage();

    void saveDraft();
    void discardDraft();
    void publishPage();

    // §2: History… on the selected page. A restore from it changes the
    // draft, so the tree and the page are re-read.
    void showHistory();

    // The page's state as the panels have it, so History and Compare ask the
    // same question of the same page the screen is showing.
    bool currentState(DocumentPageState* state);


    DocumentSpaceRepository& m_spaces;
    DocumentPageRepository&  m_pages;
    DocumentRevisionStore&   m_revisions;
    DocumentPublisher&       m_publisher;

    // What History…, Revisions… and Compare with published open
    // (document-history-spec.md §2, §3, §4.1).
    std::unique_ptr<DocumentHistoryActions> m_historyActions;

    // Save, Discard draft and Publish… — what each asks before it writes.
    std::unique_ptr<DocumentPageActions> m_pageActions;

    // What each button of the Attachments list asks before it acts (§1.1).
    std::unique_ptr<DocumentAttachmentActions> m_attachmentActions;

    DocumentAttachmentRepository& m_attachments;

    // "Does this page have unpublished changes?" and the page state built
    // from it (documents-layout-spec.md §1.3).
    DocumentPageStatus&           m_status;

    // §2.2: the search box lives in the window header; getting from one of
    // its results to a page is this screen's half of the job.
    DocumentSearchNavigation* m_searchNavigation = nullptr;
    DocumentSpacePanel* m_spacePanel = nullptr;
    DocumentTreePanel*  m_treePanel  = nullptr;
    DocumentPageView*   m_pageView   = nullptr;

    DocumentSpace m_space;
    QString       m_pageId;
};
