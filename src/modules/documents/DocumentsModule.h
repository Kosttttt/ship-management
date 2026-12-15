#pragma once

#include "app/IModule.h"
#include "core/InstallationContext.h"
#include "core/LookupItemRepository.h"
#include "core/VesselRepository.h"
#include "modules/documents/data/DocumentAppliesTo.h"
#include "modules/documents/data/DocumentAttachmentRemovals.h"
#include "modules/documents/data/DocumentAttachmentRepository.h"
#include "modules/documents/data/DocumentAttachmentSets.h"
#include "modules/documents/data/DocumentAttachmentVersions.h"
#include "modules/documents/data/DocumentControlWrites.h"
#include "modules/documents/data/DocumentFileVersions.h"
#include "modules/documents/data/DocumentFolderMoves.h"
#include "modules/documents/data/DocumentFolderRemovals.h"
#include "modules/documents/data/DocumentFolderRepository.h"
#include "modules/documents/data/DocumentHistoryReader.h"
#include "modules/documents/data/DocumentImageStore.h"
#include "modules/documents/data/DocumentPageMoves.h"
#include "modules/documents/data/DocumentPageRemovals.h"
#include "modules/documents/data/DocumentPageRepository.h"
#include "modules/documents/data/DocumentRegisterReader.h"
#include "modules/documents/data/DocumentReviews.h"
#include "modules/documents/data/DocumentRevisionStore.h"
#include "modules/documents/data/DocumentSearchIndex.h"
#include "modules/documents/data/DocumentSearchQuery.h"
#include "modules/documents/data/DocumentLibraryScope.h"
#include "modules/documents/data/DocumentSpaceRepository.h"
#include "modules/documents/data/DocumentSpaceWrites.h"
#include "modules/documents/data/DocumentStandardFolderApplier.h"
#include "modules/documents/data/DocumentStandardFolders.h"
#include "modules/documents/DocumentReviewAlertProvider.h"
#include "modules/documents/service/DocumentAttachmentFiles.h"
#include "modules/documents/data/DocumentDraftSnapshotRepository.h"
#include "modules/documents/service/DocumentCreation.h"
#include "modules/documents/service/DocumentDraftSnapshots.h"
#include "modules/documents/service/DocumentFilePublisher.h"
#include "modules/documents/service/DocumentPageStatus.h"
#include "modules/documents/service/DocumentPublisher.h"
#include "modules/documents/service/DocumentRestorer.h"
#include "modules/documents/service/DocumentRevisionWriter.h"

#include <QString>

class DocumentSearchPanel;
class DocumentsWidget;
class QSqlDatabase;

// The Document Management module — a simple Confluence
// (document-management-spec.md).
//
// Like every module it is constructed from nothing but a database connection
// and an installation context, and owns its own repositories from those,
// which is what lets ModuleRegistry register it with one line (CLAUDE.md §7).
//
// It includes **nothing** from modules/certificates/, and the build says so
// rather than trusting anyone to remember: `ShipDocuments` links `ShipCore`
// and nothing else. What it genuinely shares with that module —
// `VesselRepository` and `Vessel`, for the vessel spaces — comes from core/,
// which is the direction dependencies are allowed to point (CLAUDE.md §5).
class DocumentsModule : public IModule
{
public:
    DocumentsModule(QSqlDatabase& database, const InstallationContext& installation);

    // Out of line: it cleans up the temporary copies §1.4 leaves behind.
    ~DocumentsModule() override;

    QString id() const override;
    QString displayName() const override;
    QIcon   icon() const override;

    QWidget* createMainWidget(QWidget* parent) override;

    // documents-layout-spec.md §2.2: the search box belongs at the top right
    // of the window, not inside the screen, so this module contributes it as
    // its header widget.
    QWidget* createHeaderWidget(QWidget* parent) override;

    // documents-editor-fixes-spec.md §3.5: the two short lists this module
    // owns — owner departments and change types — as a Documents tab in
    // Settings, which is where the developer went looking for them.
    // ⋯ → Lists… inside Documents stays, and shows the same editors.
    QWidget* createSettingsPage(QWidget* parent) override;

    // §2.2: false, because a space already says which vessel a page belongs
    // to — a second selector above them would be a question nobody asked,
    // and answering it differently from the space list would be worse.
    bool usesVesselSelector() const override;

    QList<Migration>      migrations() const override;
    QList<AlertProvider*> alertProviders() override;

    // IModule::setSelectedVessel() is deliberately **not** overridden. It is
    // kept on the interface because it is generic and harmless (§4.1), but
    // this screen picks spaces in its own panel and has nothing to do with
    // the toolbar's vessel — and a module that does not care overrides
    // nothing and notices no difference.

private:
    // By value, never by reference — see InstallationContext.h. Declared
    // first, because everything below is built from it and C++ initialises
    // members in declaration order.
    InstallationContext m_installation;

    // Core-owned, and read here for two things: which vessels are active, so
    // the Library drop-down can list them, and which libraries this
    // installation may see at all (document-library-spec.md §4).
    VesselRepository m_vessels;

    // The editable short lists (document-control-register-spec.md §4). Core's
    // table and core's repository; this module asks for its two lists by key
    // and never reaches into another module's tables (CLAUDE.md §5).
    LookupItemRepository m_lookups;

    // **Who may see and change which library** (§4), in one place, consulted
    // by every repository below. Declared before all of them.
    DocumentLibraryScope m_scope;

    // The library: folders, the standard structure, and applying it (§2, §3).
    DocumentFolderRepository      m_folders;
    DocumentFolderMoves           m_folderMoves;
    DocumentFolderRemovals        m_folderRemovals;
    DocumentStandardFolders       m_standardFolders;
    DocumentStandardFolderApplier m_standardFolderApplier;

    // In the order they depend on each other: the pages ask the documents
    // about permission, the moves ask the pages, and the publisher needs all
    // three plus the revisions.
    DocumentSpaceRepository m_spaces;
    DocumentSpaceWrites     m_spaceWrites;
    DocumentPageRepository  m_pages;
    DocumentPageMoves       m_moves;
    DocumentPageRemovals    m_removals;
    DocumentRevisionStore   m_revisions;
    DocumentImageStore      m_images;

    // step4-followups-spec.md §5: a new Manual or Collection arrives with
    // its first section. After the documents and the pages, which it writes
    // to in one transaction.
    DocumentCreation        m_creation;

    // Step 3 (document-attachments-search-spec.md): the files on a page, and
    // search. In dependency order — the versions hold the bytes, the sets
    // say which versions a revision was issued with, the repository asks the
    // pages about §1.5, and removals asks the repository.
    DocumentAttachmentVersions   m_attachmentVersions;
    DocumentAttachmentSets       m_attachmentSets;
    DocumentAttachmentRepository m_attachments;
    DocumentAttachmentRemovals   m_attachmentRemovals;
    DocumentSearchIndex          m_searchIndex;
    DocumentSearchQuery          m_search;

    // documents-polish-before-import-spec.md §1: the earlier copies of a
    // page's draft. After the pages, which it reads to find the draft it is
    // preserving.
    DocumentDraftSnapshotRepository m_snapshotRows;
    DocumentDraftSnapshots          m_snapshots;

    // The one answer to "does this page have unpublished changes?"
    // (documents-layout-spec.md §1.3). Before the publisher, which asks it.
    DocumentPageStatus           m_status;

    // Publishing one page as one revision, which both kinds of publishing
    // are built out of, and then the two kinds themselves.
    DocumentRevisionWriter  m_writer;
    DocumentPublisher       m_publisher;

    // Step 2 (document-history-spec.md): reading what has been published,
    // and putting an old revision back into the draft. The reader asks the
    // spaces and the pages about visibility, and the restorer asks the
    // reader, the pages and the attachments — so both come after them.
    DocumentHistoryReader   m_history;
    DocumentRestorer        m_restorer;

    // File documents (§2): the versions, and the upload → publish workflow.
    // After the documents and the revisions, which the publisher asks.
    DocumentFileVersions  m_fileVersions;
    DocumentFilePublisher m_filePublisher;

    // **The document control register**
    // (document-control-register-spec.md §3, §7). In dependency order: the
    // two small tables first, then the writes and the one register read that
    // both of them and the lists feed.
    DocumentAppliesTo      m_appliesTo;
    DocumentReviews        m_reviews;
    DocumentControlWrites  m_controlWrites;
    DocumentRegisterReader m_registerReader;

    // §3.6: the sidebar badge and the daily banner. After the reader it
    // counts through.
    DocumentReviewAlertProvider m_reviewAlerts;

    // Getting a file out of the database and onto the computer (§1.4). The
    // folder is passed in from here and never worked out further down.
    DocumentAttachmentFiles m_files;

    // The screen and the search box in the window header
    // (documents-layout-spec.md §2.2). The shell may ask for them in either
    // order, so each is remembered and they are joined as soon as both
    // exist — a search box wired to nothing would simply do nothing, which
    // is the failure this module has just spent a round removing.
    DocumentsWidget*     m_screen      = nullptr;
    DocumentSearchPanel* m_searchPanel = nullptr;

    void joinSearchToScreen();
};
