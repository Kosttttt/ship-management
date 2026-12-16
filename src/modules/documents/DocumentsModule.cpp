#include "modules/documents/DocumentsModule.h"

#include "core/LookupReferences.h"
#include "core/LookupListDefaults.h"
#include "modules/documents/ui/DocumentListsPanel.h"
#include "modules/documents/ui/DocumentSearchPanel.h"
#include "modules/documents/ui/DocumentsWidget.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QStandardPaths>

DocumentsModule::DocumentsModule(QSqlDatabase& database, const InstallationContext& installation)
    : m_installation(installation)
    , m_vessels(database, installation)
    , m_lookups(database, installation)
    , m_scope(installation, m_vessels)
    , m_folders(database, m_scope, installation.nodeId())
    , m_folderMoves(database, m_folders)
    , m_folderRemovals(database, m_folders)
    , m_standardFolders(database, m_scope, installation.nodeId())
    , m_standardFolderApplier(database, m_scope, m_folders, m_vessels)
    , m_spaces(database, m_scope, installation.nodeId())
    , m_spaceWrites(database, m_spaces)
    , m_pages(database, m_spaces)
    , m_moves(database, m_pages)
    , m_removals(database, m_pages)
    , m_revisions(database, installation.nodeId())
    , m_images(database, installation.nodeId())
    , m_creation(database, m_spaceWrites, m_pages)
    , m_attachmentVersions(database, installation.nodeId())
    , m_attachmentSets(database, installation.nodeId())
    , m_attachments(database, m_pages, m_attachmentSets, m_attachmentVersions,
                    installation.nodeId())
    , m_attachmentRemovals(database, m_attachments, m_attachmentSets)
    , m_searchIndex(database)
    , m_search(database, m_spaces)
    , m_snapshotRows(database, installation.nodeId())
    , m_snapshots(m_pages, m_snapshotRows)
    , m_status(m_revisions, m_attachments, m_snapshotRows)
    , m_writer(m_pages, m_revisions, m_searchIndex, m_attachmentSets)
    , m_publisher(database, m_spaces, m_pages, m_removals, m_revisions, m_writer, m_status)
    , m_history(database, m_spaces, m_pages)
    , m_restorer(database, m_pages, m_history, m_attachments, m_attachmentRemovals,
                 m_attachmentSets, m_attachmentVersions, m_snapshots)
    , m_fileVersions(database, installation.nodeId())
    , m_filePublisher(database, m_spaces, m_fileVersions, m_revisions)
    // §1.4: a folder of the program's own, under the computer's temporary
    // location, passed down from here. Nothing below this line ever works
    // out a path for itself (CLAUDE.md §10.1).
    , m_appliesTo(database, installation.nodeId())
    , m_reviews(database, installation.nodeId())
    , m_controlWrites(database, m_spaces, m_appliesTo, m_reviews)
    , m_registerReader(database, m_spaces, m_appliesTo, m_reviews, m_lookups)
    , m_reviewAlerts(m_scope, m_registerReader, installation)
    , m_files(QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
                  .filePath(QStringLiteral("Ship Management/document-attachments")))
{
    // documents-editor-redesign-spec.md §9.1: this module's four references
    // to the editable lists, declared where they are owned. Nothing outside
    // this module knows these columns exist, and the shared list editor can
    // still tell whether a vessel type or a department is in use.
    LookupReferences::shared().declare(QStringLiteral("document_space"),
                                      QStringLiteral("owner_department_id"));
    LookupReferences::shared().declare(QStringLiteral("document_applies_to"),
                                      QStringLiteral("vessel_type_id"));
    LookupReferences::shared().declare(QStringLiteral("document_space_revision"),
                                      QStringLiteral("change_type_id"));
    LookupReferences::shared().declare(QStringLiteral("document_page_revision"),
                                      QStringLiteral("change_type_id"));

    // Copies left behind by a program that closed badly (§1.4). At the start,
    // because the start is the only moment anybody is certain nothing is
    // using them.
    m_files.cleanUp();
}

DocumentsModule::~DocumentsModule()
{
    // And again on the way out, which is the ordinary case.
    m_files.cleanUp();
}

QString DocumentsModule::id() const
{
    return QStringLiteral("documents");
}

QString DocumentsModule::displayName() const
{
    return QCoreApplication::translate("DocumentsModule", "Documents");
}

QIcon DocumentsModule::icon() const
{
    // Blank, like the certificates module's: there are no icon assets in
    // resources/ yet. A cosmetic gap, not a blocking one.
    return QIcon();
}

QWidget* DocumentsModule::createMainWidget(QWidget* parent)
{
    // §2.3: revisions published before migration 015 have no plain text and
    // nothing to find them by, so they are filled in once — here, the first
    // time the screen opens after the update, rather than at start-up, so a
    // program that never opens Documents never does the work. It also
    // repairs an index row that has gone missing, which is why it runs every
    // time and not only once.
    int indexed = 0;
    if (!m_searchIndex.fillInMissing(&indexed)) {
        // Not fatal: the pages are all still readable, and search will try
        // again the next time this screen opens.
        qWarning() << "Could not index the published revisions:"
                   << m_searchIndex.errorString();
    } else if (indexed > 0) {
        qInfo() << "Indexed" << indexed << "published revisions for search";
    }

    // §2: the standard vessel folder structure, and every vessel library
    // that has not got it yet. The seed writes the default structure only
    // into an empty table, and Apply adds missing folders only — so both are
    // safe to run every time this screen opens, and a vessel added to the
    // fleet since last time gets its folders without anybody pressing
    // anything.
    if (!m_standardFolders.ensureSeeded()) {
        qWarning() << "Could not write the standard folders:"
                   << m_standardFolders.errorString();
    }

    // §4: the two lists this module owns, seeded into an **empty list only**,
    // the same rule the standard folders follow above and for the same
    // reason — the office owns the list from then on, and a later start-up
    // must not undo its edits. Nothing happens on a vessel installation,
    // which has no business inventing the office's lists.
    if (!m_lookups.ensureSeeded(LookupList::documentDepartment(),
                                LookupListDefaults::documentDepartments())
        || !m_lookups.ensureSeeded(LookupList::documentChangeType(),
                                   LookupListDefaults::documentChangeTypes())) {
        qWarning() << "Could not write the document lists:" << m_lookups.errorString();
    }

    int addedFolders = 0;
    if (!m_standardFolderApplier.applyToAllVessels(&addedFolders)) {
        // Not fatal: the libraries are all still readable, and the folders
        // will be added the next time this screen opens.
        qWarning() << "Could not apply the standard folders:"
                   << m_standardFolderApplier.errorString();
    } else if (addedFolders > 0) {
        qInfo() << "Added" << addedFolders << "standard folders";
    }

    m_screen = new DocumentsWidget(
        m_scope, m_folders, m_folderMoves, m_folderRemovals, m_standardFolderApplier,
        m_standardFolders, m_spaces, m_spaceWrites, m_pages, m_moves, m_removals, m_revisions,
        m_publisher, m_history, m_restorer, m_images, m_attachments, m_attachmentVersions,
        m_attachmentRemovals, m_attachmentSets, m_files, m_fileVersions, m_filePublisher,
        m_search, m_status, m_lookups, m_controlWrites, m_appliesTo, m_registerReader,
        m_vessels, m_creation, m_snapshots, parent);
    joinSearchToScreen();
    return m_screen;
}

QList<Migration> DocumentsModule::migrations() const
{
    // Deliberately empty, the same call the certificates module makes:
    // migrations/ stays one flat, globally numbered folder, and 013 and 014
    // are listed in CMakeLists.txt exactly as 001 is.
    return {};
}

QList<AlertProvider*> DocumentsModule::alertProviders()
{
    // document-control-register-spec.md §3.6: documents whose review is
    // overdue or due within 30 days. Step 1 of this module had nothing that
    // fell due; a review interval is the first thing that does.
    return {&m_reviewAlerts};
}

QWidget* DocumentsModule::createHeaderWidget(QWidget* parent)
{
    // §2.2: the search box, at the top right of the window. Made here so the
    // shell does not have to know what kind of widget it is.
    m_searchPanel = new DocumentSearchPanel(m_search, parent);
    joinSearchToScreen();
    return m_searchPanel;
}

QWidget* DocumentsModule::createSettingsPage(QWidget* parent)
{
    // §3.5. Office only in the sense that a vessel sees them and cannot
    // change them, which the panel shows and the repository enforces.
    return new DocumentListsPanel(m_lookups, m_installation.mode() == InstallationMode::Office, parent);
}

bool DocumentsModule::usesVesselSelector() const
{
    return false;
}

void DocumentsModule::joinSearchToScreen()
{
    // Either order: whichever the shell asks for second is what joins them.
    if (m_screen != nullptr && m_searchPanel != nullptr) {
        m_screen->useSearchPanel(m_searchPanel);
    }
}
