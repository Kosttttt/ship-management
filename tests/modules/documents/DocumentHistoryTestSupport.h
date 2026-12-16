#pragma once

#include "DocumentTestSupport.h"

#include "core/LookupItemRepository.h"
#include "core/LookupListDefaults.h"
#include "core/VesselRepository.h"
#include "modules/documents/data/DocumentAppliesTo.h"
#include "modules/documents/data/DocumentAttachmentRemovals.h"
#include "modules/documents/data/DocumentAttachmentRepository.h"
#include "modules/documents/data/DocumentAttachmentSets.h"
#include "modules/documents/data/DocumentAttachmentVersions.h"
#include "modules/documents/data/DocumentControlWrites.h"
#include "modules/documents/data/DocumentDraftSnapshotRepository.h"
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
#include "modules/documents/service/DocumentCreation.h"
#include "modules/documents/service/DocumentDraftSnapshots.h"
#include "modules/documents/service/DocumentFilePublisher.h"
#include "modules/documents/service/DocumentPageStatus.h"
#include "modules/documents/service/DocumentPublisher.h"
#include "modules/documents/service/DocumentRestorer.h"
#include "modules/documents/service/DocumentRevisionWriter.h"

// **The module's whole stack**, on a temporary database, for the suites that
// need more than one piece of it at once — history, restore, publishing,
// pictures and attachments.
//
// It started in step 2 as the history suites' fixture and grew into this when
// step 3 gave publishing three more things to depend on. One fixture rather
// than a block of eight declarations at the top of every test: the suites
// that had those blocks were a third constructor calls, and every change to a
// constructor meant editing eleven copies of the same six lines.
//
// Still separate from DocumentTestSupport.h, which stays as the small shared
// pieces — opening a temporary database, the installation contexts, seeding a
// vessel — so a suite that needs only those is not made to compile all of
// this.
namespace DocumentHistoryTestSupport {

// Held by value and never copied, because each piece holds references to the
// ones above it. In dependency order, which is also the order the module
// itself builds them in.
struct Stack {
    QSqlDatabase            db;
    VesselRepository        vessels;

    // The editable short lists (document-control-register-spec.md §4), which
    // publishing now needs: every new revision carries a change type from
    // this list (§3.2).
    LookupItemRepository    lookups;

    // document-library-spec.md §4: every repository asks this one object who
    // may see and change which library, which is why it comes before them.
    DocumentLibraryScope    scope;

    DocumentSpaceRepository spaces;
    DocumentSpaceWrites     spaceWrites;
    DocumentPageRepository  pages;
    DocumentRevisionStore   revisions;
    DocumentPageRemovals    pageRemovals;
    DocumentPageMoves       moves;
    DocumentImageStore      images;

    DocumentAttachmentVersions   versions;
    DocumentAttachmentSets       sets;
    DocumentAttachmentRepository attachments;
    DocumentAttachmentRemovals   attachmentRemovals;
    DocumentSearchIndex          searchIndex;
    DocumentSearchQuery          search;

    DocumentFolderRepository      folders;
    DocumentFolderMoves           folderMoves;
    DocumentFolderRemovals        folderRemovals;
    DocumentStandardFolders       standardFolders;
    DocumentStandardFolderApplier standardApplier;

    DocumentFileVersions  fileVersions;
    DocumentFilePublisher filePublisher;

    // documents-polish-before-import-spec.md §1: earlier copies of a
    // page's draft, so draft text has the way back that published text
    // has had since step 2.
    DocumentDraftSnapshotRepository snapshotRows;
    DocumentDraftSnapshots          snapshots;

    DocumentPageStatus     status;
    DocumentRevisionWriter writer;
    DocumentPublisher      publisher;
    DocumentHistoryReader  history;
    DocumentRestorer       restorer;

    // The document control register (document-control-register-spec.md §3,
    // §7), in the order the module builds it.
    DocumentAppliesTo      appliesTo;
    DocumentReviews        reviews;
    DocumentControlWrites  controlWrites;
    DocumentRegisterReader registerReader;

    // step4-followups-spec.md §5: creating a document and its first section
    // together, which the library tree now does.
    DocumentCreation       creation;

    Stack(QSqlDatabase database, const InstallationContext& installation)
        : db(database)
        , vessels(db, installation)
        , lookups(db, installation)
        , scope(installation, vessels)
        , spaces(db, scope, installation.nodeId())
        , spaceWrites(db, spaces)
        , pages(db, spaces)
        , revisions(db, installation.nodeId())
        , pageRemovals(db, pages)
        , moves(db, pages)
        , images(db, installation.nodeId())
        , versions(db, installation.nodeId())
        , sets(db, installation.nodeId())
        , attachments(db, pages, sets, versions, installation.nodeId())
        , attachmentRemovals(db, attachments, sets)
        , searchIndex(db)
        , search(db, spaces)
        , folders(db, scope, installation.nodeId())
        , folderMoves(db, folders)
        , folderRemovals(db, folders)
        , standardFolders(db, scope, installation.nodeId())
        , standardApplier(db, scope, folders, vessels)
        , fileVersions(db, installation.nodeId())
        , filePublisher(db, spaces, fileVersions, revisions)
        , snapshotRows(db, installation.nodeId())
        , snapshots(pages, snapshotRows)
        , status(revisions, attachments, snapshotRows)
        , writer(pages, revisions, searchIndex, sets)
        , publisher(db, spaces, pages, pageRemovals, revisions, writer, status)
        , history(db, spaces, pages)
        , restorer(db, pages, history, attachments, attachmentRemovals, sets, versions,
                   snapshots)
        , appliesTo(db, installation.nodeId())
        , reviews(db, installation.nodeId())
        , controlWrites(db, spaces, appliesTo, reviews)
        , registerReader(db, spaces, appliesTo, reviews, lookups)
        , creation(db, spaceWrites, pages)
    {
        // The same seed the module does when its screen opens (§4): into an
        // empty list only, so a suite that writes its own entries keeps them.
        lookups.ensureSeeded(LookupList::documentChangeType(),
                             LookupListDefaults::documentChangeTypes());
        lookups.ensureSeeded(LookupList::documentDepartment(),
                             LookupListDefaults::documentDepartments());
    }

    Stack(const Stack&)            = delete;
    Stack& operator=(const Stack&) = delete;
};

// A document at the top of the **Company library** — what createCompanySpace
// made before the library existed, and where §3.2 of
// document-library-spec.md says those spaces end up. An empty folder id is
// the top level of a library, and an empty vessel id is the Company one.
inline bool addDocument(Stack& s, const QString& name, SpaceKind kind, QString* newId)
{
    return s.spaceWrites.create(QString(), QString(), name, kind, QString(), newId);
}

// The same in a vessel's library, or inside a folder.
inline bool addDocumentIn(Stack& s, const QString& vesselId, const QString& folderId,
                          const QString& name, SpaceKind kind, QString* newId)
{
    return s.spaceWrites.create(vesselId, folderId, name, kind, QString(), newId);
}

// §3.2's revision line, filled in the way a publish dialog would fill it:
// the first change type the office offers, and today.
//
// A helper rather than a literal at each call site, because the change type
// has to be a **real row** — the column is a foreign key into `lookup_item`,
// and these suites run with foreign keys on.
inline DocumentRevisionControl anyControl(Stack& s)
{
    QList<LookupItem> changeTypes;
    if (!s.lookups.list(LookupList::documentChangeType(), &changeTypes)
        || changeTypes.isEmpty()) {
        return {};
    }

    DocumentRevisionControl control;
    control.changeTypeId  = changeTypes.first().id;
    control.effectiveDate = QDate::currentDate();
    return control;
}

inline QString paragraph(const QString& text)
{
    return QStringLiteral("<p>%1</p>").arg(text);
}

// Publishes one Collection page three times, so there is a history to look
// at: Issue 1, Issue 2, Issue 3. Returns the page's id, or an empty string
// when something went wrong, which every caller checks.
inline QString publishThreeTimes(Stack& s, const QString& spaceId, const QString& title)
{
    QString pageId;
    if (!s.pages.create(spaceId, QString(), title, &pageId)) {
        return QString();
    }
    for (int number = 1; number <= 3; ++number) {
        const QString note = QStringLiteral("Issue %1").arg(number);
        if (!s.pages.saveDraft(pageId, title, paragraph(note))
            || !s.publisher.publishPage(pageId, note, anyControl(s))) {
            return QString();
        }
    }
    return pageId;
}

} // namespace DocumentHistoryTestSupport
