#pragma once

#include "modules/documents/domain/DocumentPage.h"
#include "modules/documents/domain/DocumentSpace.h"
#include "modules/documents/ui/DocumentLibraryNode.h"

#include <QString>
#include <QWidget>

#include <memory>

class DocumentAttachmentActions;
class DocumentAttachmentFiles;
class DocumentAttachmentPanel;
class DocumentPageOutline;
class DocumentSideColumn;
class DocumentAttachmentRemovals;
class DocumentAttachmentRepository;
class DocumentAttachmentSets;
class DocumentAttachmentVersions;
class DocumentAppliesTo;
class DocumentColumnLayout;
class DocumentCreation;
class DocumentDraftSnapshots;
class DocumentControlWiring;
class DocumentControlWrites;
class DocumentDetailPresenter;
class DocumentDetailView;
class DocumentFileActions;
class DocumentFilePublisher;
class DocumentFileVersions;
class DocumentFolderMoves;
class DocumentFolderRemovals;
class DocumentFolderRepository;
class DocumentHistoryActions;
class DocumentHistoryReader;
class DocumentImageStore;
class DocumentLibraryPanel;
class DocumentReadingMode;
class DocumentLibraryScope;
class DocumentLibrarySelector;
class DocumentLibraryTree;
class DocumentOverviewView;
class DocumentPageActions;
class DocumentPageMoves;
class DocumentPageStatus;
class DocumentPageRemovals;
class DocumentPageRepository;
class DocumentPublisher;
class DocumentRegisterReader;
class DocumentRestorer;
class DocumentRevisionStore;
class DocumentSearchNavigation;
class DocumentSearchPanel;
class DocumentSearchQuery;
class LookupItemRepository;
class VesselRepository;
class DocumentSpaceRepository;
class DocumentSpaceWrites;
class DocumentStandardFolderApplier;
class DocumentStandardFolders;

// The Documents screen — **three columns** (document-library-spec.md §5): the
// library tree on the left, what is selected in the middle, attachments on
// the right.
//
// It owns the columns and the wiring between them — which library is chosen,
// which document, which page, and what each button means. Every rule it needs
// is asked of a repository rather than kept here (CLAUDE.md §4 rule 3).
//
// It replaces the two-column screen of step 1: DocumentSpacePanel and
// DocumentTreePanel are gone, because §5 asks for one tree of folders →
// documents → pages rather than a drop-down of spaces above a tree of pages.
class DocumentsWidget : public QWidget
{
    Q_OBJECT

public:
    DocumentsWidget(DocumentLibraryScope& scope, DocumentFolderRepository& folders,
                    DocumentFolderMoves& folderMoves, DocumentFolderRemovals& folderRemovals,
                    DocumentStandardFolderApplier& standardFolders,
                    DocumentStandardFolders&       standardStructure,
                    DocumentSpaceRepository& spaces, DocumentSpaceWrites& spaceWrites,
                    DocumentPageRepository& pages, DocumentPageMoves& moves,
                    DocumentPageRemovals& removals, DocumentRevisionStore& revisions,
                    DocumentPublisher& publisher, DocumentHistoryReader& history,
                    DocumentRestorer& restorer, DocumentImageStore& images,
                    DocumentAttachmentRepository& attachments,
                    DocumentAttachmentVersions&   attachmentVersions,
                    DocumentAttachmentRemovals&   attachmentRemovals,
                    DocumentAttachmentSets& attachmentSets, DocumentAttachmentFiles& files,
                    DocumentFileVersions& fileVersions, DocumentFilePublisher& filePublisher,
                    DocumentSearchQuery& search, DocumentPageStatus& status,
                    LookupItemRepository& lookups, DocumentControlWrites& controlWrites,
                    DocumentAppliesTo& appliesTo, DocumentRegisterReader& registerReader,
                    VesselRepository& vessels, DocumentCreation& creation,
                    DocumentDraftSnapshots& snapshots, QWidget* parent = nullptr);

    // Out of line because the action objects hold types this header only
    // names.
    ~DocumentsWidget() override;

    // The search box the module contributed to the window header
    // (documents-layout-spec.md §2.2). Given rather than owned, because the
    // box is not on this screen any more — but what a result means still is.
    void useSearchPanel(DocumentSearchPanel* panel);

    // **What the attention line's View button asks for**
    // (step4-followups-spec.md §6): the given library, with the register
    // open and narrowed to the reviews that are due or overdue. An empty
    // vessel id is the Company library, as everywhere else in this module.
    void showReviewsDue(const QString& vesselId);

private:
    void saveDraftFor(const QString& pageId, const QString& title,
                      const QString& content);
    void discardDraft();
    void publishPage();

    // §2: History… on the selected page. A restore from it changes the
    // draft, so the tree and the page are re-read.
    void showHistory();

    // Everything that follows a write: the tree's markers and titles, then
    // the two right-hand columns. In one place, because every action on this
    // screen needs exactly this.
    void reloadAfterChange();

    // Wiring, in the order the columns are built. Separate functions because
    // one constructor doing all of it was what pushed this file over the
    // ~300-line rule last time (CLAUDE.md §9).
    void connectTree();
    void connectPageView();


    // What is selected and what the middle and right columns therefore show
    // (§5). It holds which document and which page, because everything here
    // acts on those two.
    std::unique_ptr<DocumentDetailPresenter> m_presenter;

    // What History…, Revisions… and Compare with published open
    // (document-history-spec.md §2, §3, §4.1).
    std::unique_ptr<DocumentHistoryActions> m_historyActions;

    // Save, Discard draft and Publish… — what each asks before it writes.
    std::unique_ptr<DocumentPageActions> m_pageActions;

    // What each button of the Attachments column asks before it acts (§1.1).
    std::unique_ptr<DocumentAttachmentActions> m_attachmentActions;

    // And the same for a File document's own buttons (§5).
    std::unique_ptr<DocumentFileActions> m_fileActions;

    // The whole of the document control register, joined to this screen
    // (document-control-register-spec.md §3.1, §3.5, §3.6, §3.7, §4).
    std::unique_ptr<DocumentControlWiring> m_control;

    // §2.2: the search box lives in the window header; getting from one of
    // its results to a page is this screen's half of the job.
    DocumentSearchNavigation* m_searchNavigation = nullptr;

    DocumentLibrarySelector* m_selector     = nullptr;
    DocumentLibraryTree*     m_tree         = nullptr;
    // §3 of documents-polish-before-import-spec.md: reading mode.
    DocumentReadingMode*     m_reading      = nullptr;

    DocumentLibraryPanel*    m_libraryPanel = nullptr;
    DocumentDetailView*      m_detail       = nullptr;
    DocumentAttachmentPanel* m_attachmentPanel = nullptr;
    DocumentPageOutline*     m_outline         = nullptr;
    DocumentSideColumn*      m_sideColumn      = nullptr;

    // §6: where the three columns are, and how a folded one comes back.
    // Owned by the splitter, like every other widget here.
    DocumentColumnLayout* m_columns = nullptr;
};
