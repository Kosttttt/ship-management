#include "modules/documents/DocumentsModule.h"

#include "modules/documents/ui/DocumentSearchPanel.h"
#include "modules/documents/ui/DocumentsWidget.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QStandardPaths>

DocumentsModule::DocumentsModule(QSqlDatabase& database, const InstallationContext& installation)
    : m_installation(installation)
    , m_vessels(database, installation)
    , m_spaces(database, installation, m_vessels)
    , m_vesselSpaces(database, installation, m_vessels)
    , m_pages(database, m_spaces)
    , m_moves(database, m_pages)
    , m_removals(database, m_pages)
    , m_revisions(database, installation.nodeId())
    , m_images(database, installation.nodeId())
    , m_attachmentVersions(database, installation.nodeId())
    , m_attachmentSets(database, installation.nodeId())
    , m_attachments(database, m_pages, m_attachmentSets, m_attachmentVersions,
                    installation.nodeId())
    , m_attachmentRemovals(database, m_attachments, m_attachmentSets)
    , m_searchIndex(database)
    , m_search(database, m_spaces)
    , m_status(m_revisions, m_attachments)
    , m_writer(m_pages, m_revisions, m_searchIndex, m_attachmentSets)
    , m_publisher(database, m_spaces, m_pages, m_removals, m_revisions, m_writer, m_status)
    , m_history(database, m_spaces, m_pages)
    , m_restorer(database, m_pages, m_history, m_attachments, m_attachmentRemovals,
                 m_attachmentSets, m_attachmentVersions)
    // §1.4: a folder of the program's own, under the computer's temporary
    // location, passed down from here. Nothing below this line ever works
    // out a path for itself (CLAUDE.md §10.1).
    , m_files(QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
                  .filePath(QStringLiteral("Ship Management/document-attachments")))
{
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
    // §4.3: one space per active vessel, made the first time this screen is
    // built rather than at start-up, so a program that never opens Documents
    // never writes a row — and idempotent, so opening it again changes
    // nothing.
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

    int created = 0;
    if (!m_vesselSpaces.ensureAll(&created)) {
        // Not fatal: the company spaces are still readable, and the vessel
        // spaces will be made the next time this screen opens.
        qWarning() << "Could not create the vessel spaces:" << m_vesselSpaces.errorString();
    }

    m_screen = new DocumentsWidget(m_spaces, m_pages, m_moves, m_removals, m_revisions,
                                   m_publisher, m_history, m_restorer, m_images, m_attachments,
                                   m_attachmentVersions, m_attachmentRemovals,
                                   m_attachmentSets, m_files, m_search, m_status, parent);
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
    // Nothing to alert about: this module has no dates that fall due (§1 of
    // its spec — no expiry or review tracking). A later step may add
    // something; step 1 does not.
    return {};
}

QWidget* DocumentsModule::createHeaderWidget(QWidget* parent)
{
    // §2.2: the search box, at the top right of the window. Made here so the
    // shell does not have to know what kind of widget it is.
    m_searchPanel = new DocumentSearchPanel(m_search, parent);
    joinSearchToScreen();
    return m_searchPanel;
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
