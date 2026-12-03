#include "DocumentTestSupport.h"

#include "core/VesselRepository.h"
#include "modules/documents/data/DocumentLibraryScope.h"
#include "modules/documents/data/DocumentPageRepository.h"
#include "modules/documents/data/DocumentSpaceRepository.h"
#include "modules/documents/data/DocumentSpaceWrites.h"

#include <QtTest>

using namespace DocumentTestSupport;

// **Who sees and may change which library** (document-library-spec.md §4 and
// §6; document-management-spec.md §4.3 before it).
//
// These are the rules that matter most. A screen that forgot them would let a
// ship issue its own revision of the company's SMS, or show one vessel
// another's paperwork — which is why they are tested here, in the repository,
// with no widget in sight (CLAUDE.md §3).
//
// **What changed with the library** (§3.2): a vessel no longer has one space
// created for it. It has a *library*, which may hold any number of documents
// in any number of folders, and the question "may this installation write
// here" is asked of DocumentLibraryScope by every repository in the module.
// So the four tests this suite used to have about one-space-per-vessel are
// gone, and what they were really protecting — an archived vessel
// disappearing without its rows being destroyed — is tested here as its
// library disappearing from the drop-down.
class TestDocumentSpaces : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void theOfficeCreatesAndEditsCompanyDocuments();
    void aVesselCannotCreateACompanyDocument();
    void aVesselSeesCompanyDocumentsReadOnly();
    void aVesselMayCreateDocumentsInItsOwnLibrary();
    void aVesselNeverSeesAnotherVesselsLibrary();

    void theDropDownListsCompanyThenEveryVisibleVessel();
    void anArchivedVesselsLibraryIsHiddenNotDeleted();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    QString m_connectionName;
    QString m_ownVesselId;
    QString m_otherVesselId;
};

void TestDocumentSpaces::init()
{
    m_connectionName = QStringLiteral("docspaces_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));

    QSqlDatabase db = database();
    m_ownVesselId   = seedVessel(db, QStringLiteral("v1"), QStringLiteral("V UNO"),
                                 QStringLiteral("9074729"));
    m_otherVesselId = seedVessel(db, QStringLiteral("v2"), QStringLiteral("V TRE"),
                                 QStringLiteral("9074730"));
    QVERIFY(!m_ownVesselId.isEmpty());
    QVERIFY(!m_otherVesselId.isEmpty());
}

void TestDocumentSpaces::cleanup()
{
    closeDatabase(m_connectionName);
}

void TestDocumentSpaces::theOfficeCreatesAndEditsCompanyDocuments()
{
    QSqlDatabase            db = database();
    VesselRepository        vessels(db, officeContext());
    DocumentLibraryScope    scope(officeContext(), vessels);
    DocumentSpaceRepository spaces(db, scope, officeContext().nodeId());
    DocumentSpaceWrites     writes(db, spaces);

    QString id;
    QVERIFY2(writes.create(QString(), QString(), QStringLiteral("SMS Manual"),
                           SpaceKind::Manual, QString(), &id),
             qPrintable(writes.errorString()));
    QVERIFY(writes.rename(id, QStringLiteral("SMS Manual, 2026")));

    QList<DocumentSpace> listed;
    QVERIFY(spaces.list(&listed));
    QCOMPARE(listed.size(), 1);
    QCOMPARE(listed.first().name, QStringLiteral("SMS Manual, 2026"));
    QCOMPARE(listed.first().kind, SpaceKind::Manual);
    QVERIFY(!listed.first().isVesselSpace());

    // At the top of the Company library, which is where §3.2 puts the spaces
    // that existed before folders did.
    QVERIFY(listed.first().folderId.isEmpty());
    QVERIFY(spaces.mayEdit(listed.first()));

    QVERIFY(writes.softDelete(id));
    QVERIFY(spaces.list(&listed));
    QVERIFY(listed.isEmpty());
}

void TestDocumentSpaces::aVesselCannotCreateACompanyDocument()
{
    QSqlDatabase              db      = database();
    const InstallationContext context = vesselContext(m_ownVesselId, QStringLiteral("9074729"));
    VesselRepository          vessels(db, context);
    DocumentLibraryScope      scope(context, vessels);
    DocumentSpaceRepository   spaces(db, scope, context.nodeId());
    DocumentSpaceWrites       writes(db, spaces);

    QVERIFY(!writes.create(QString(), QString(), QStringLiteral("Invented On Board"),
                           SpaceKind::Manual, QString(), nullptr));
    QVERIFY2(writes.errorString().contains(QStringLiteral("office")),
             qPrintable(writes.errorString()));
    QCOMPARE(rowCountOf(db, QStringLiteral("document_space")), 0);
}

void TestDocumentSpaces::aVesselSeesCompanyDocumentsReadOnly()
{
    QSqlDatabase            db = database();
    VesselRepository        officeVessels(db, officeContext());
    DocumentLibraryScope    officeScope(officeContext(), officeVessels);
    DocumentSpaceRepository office(db, officeScope, officeContext().nodeId());
    DocumentSpaceWrites     officeWrites(db, office);

    QString companyId;
    QVERIFY(officeWrites.create(QString(), QString(), QStringLiteral("SMS Manual"),
                                SpaceKind::Manual, QString(), &companyId));

    const InstallationContext onBoardContext =
        vesselContext(m_ownVesselId, QStringLiteral("9074729"));
    VesselRepository        onBoardVessels(db, onBoardContext);
    DocumentLibraryScope    onBoardScope(onBoardContext, onBoardVessels);
    DocumentSpaceRepository onBoard(db, onBoardScope, onBoardContext.nodeId());
    DocumentSpaceWrites     onBoardWrites(db, onBoard);

    // Visible: a ship has to be able to read the company's SMS.
    std::optional<DocumentSpace> company;
    QVERIFY(onBoard.findById(companyId, &company));
    QVERIFY2(company.has_value(), "a vessel must be able to read company documents");

    // Read-only: it will arrive from the office by package in step 6, and
    // until then nothing on board may change it (§4).
    QVERIFY(!onBoard.mayEdit(*company));
    QVERIFY(!onBoardWrites.rename(companyId, QStringLiteral("Renamed On Board")));
    QVERIFY(!onBoardWrites.softDelete(companyId));

    // And the stored row is untouched, not merely the call refused.
    std::optional<DocumentSpace> reread;
    QVERIFY(office.findById(companyId, &reread));
    QCOMPARE(reread->name, QStringLiteral("SMS Manual"));
}

void TestDocumentSpaces::aVesselMayCreateDocumentsInItsOwnLibrary()
{
    QSqlDatabase              db      = database();
    const InstallationContext context = vesselContext(m_ownVesselId, QStringLiteral("9074729"));
    VesselRepository          vessels(db, context);
    DocumentLibraryScope      scope(context, vessels);
    DocumentSpaceRepository   spaces(db, scope, context.nodeId());
    DocumentSpaceWrites       writes(db, spaces);

    // §3.2 removed the UNIQUE on vessel_id, so a ship may now have as many
    // documents as it likes — which is the whole point of a library.
    QString first;
    QString second;
    QVERIFY2(writes.create(m_ownVesselId, QString(), QStringLiteral("Ship's circulars"),
                           SpaceKind::Collection, QString(), &first),
             qPrintable(writes.errorString()));
    QVERIFY(writes.create(m_ownVesselId, QString(), QStringLiteral("Mooring plan"),
                          SpaceKind::File, QString(), &second));

    QList<DocumentSpace> listed;
    QVERIFY(spaces.list(&listed));
    QCOMPARE(listed.size(), 2);
    for (const DocumentSpace& document : listed) {
        QVERIFY(document.isVesselSpace());
        QCOMPARE(document.vesselId, m_ownVesselId);

        // The other half of §4, and the half that makes the module usable at
        // sea: its own library is entirely the ship's.
        QVERIFY(spaces.mayEdit(document));
    }

    QVERIFY2(writes.rename(first, QStringLiteral("V UNO — circulars")),
             qPrintable(writes.errorString()));
}

void TestDocumentSpaces::aVesselNeverSeesAnotherVesselsLibrary()
{
    QSqlDatabase            db = database();
    VesselRepository        officeVessels(db, officeContext());
    DocumentLibraryScope    officeScope(officeContext(), officeVessels);
    DocumentSpaceRepository office(db, officeScope, officeContext().nodeId());
    DocumentSpaceWrites     officeWrites(db, office);

    QString mine;
    QString theirs;
    QVERIFY(officeWrites.create(m_ownVesselId, QString(), QStringLiteral("V UNO reports"),
                                SpaceKind::Collection, QString(), &mine));
    QVERIFY(officeWrites.create(m_otherVesselId, QString(), QStringLiteral("V TRE reports"),
                                SpaceKind::Collection, QString(), &theirs));

    const InstallationContext context = vesselContext(m_ownVesselId, QStringLiteral("9074729"));
    VesselRepository          vessels(db, context);
    DocumentLibraryScope      scope(context, vessels);
    DocumentSpaceRepository   onBoard(db, scope, context.nodeId());

    QList<DocumentSpace> listed;
    QVERIFY(onBoard.list(&listed));
    QCOMPARE(listed.size(), 1);
    QCOMPARE(listed.first().vesselId, m_ownVesselId);

    // Nor by id, which is the route a screen would take.
    std::optional<DocumentSpace> others;
    QVERIFY(onBoard.findById(theirs, &others));
    QVERIFY2(!others.has_value(), "another vessel's document must not be readable by id");

    // Nor is the library itself admitted to exist (§4).
    bool visible = true;
    QVERIFY(scope.maySee(m_otherVesselId, &visible));
    QVERIFY(!visible);
}

void TestDocumentSpaces::theDropDownListsCompanyThenEveryVisibleVessel()
{
    QSqlDatabase         db = database();
    VesselRepository     officeVessels(db, officeContext());
    DocumentLibraryScope officeScope(officeContext(), officeVessels);

    QList<DocumentLibrary> libraries;
    QVERIFY(officeScope.libraries(&libraries));
    QCOMPARE(libraries.size(), 3); // Company, V TRE, V UNO
    QVERIFY(libraries.first().isCompany());

    // §5: a vessel installation's drop-down holds two entries — the Company
    // library it may read, and its own.
    const InstallationContext context = vesselContext(m_ownVesselId, QStringLiteral("9074729"));
    VesselRepository          vessels(db, context);
    DocumentLibraryScope      scope(context, vessels);

    QVERIFY(scope.libraries(&libraries));
    QCOMPARE(libraries.size(), 2);
    QVERIFY(libraries.first().isCompany());
    QCOMPARE(libraries.last().vesselId, m_ownVesselId);
}

void TestDocumentSpaces::anArchivedVesselsLibraryIsHiddenNotDeleted()
{
    QSqlDatabase            db = database();
    VesselRepository        vessels(db, officeContext());
    DocumentLibraryScope    scope(officeContext(), vessels);
    DocumentSpaceRepository spaces(db, scope, officeContext().nodeId());
    DocumentSpaceWrites     writes(db, spaces);

    QVERIFY(writes.create(m_ownVesselId, QString(), QStringLiteral("V UNO reports"),
                          SpaceKind::Collection, QString(), nullptr));
    QVERIFY(writes.create(m_otherVesselId, QString(), QStringLiteral("V TRE reports"),
                          SpaceKind::Collection, QString(), nullptr));

    // Archive V TRE the way the vessel screen does.
    QVERIFY(vessels.archive(m_otherVesselId));

    QList<DocumentLibrary> libraries;
    QVERIFY(scope.libraries(&libraries));
    QCOMPARE(libraries.size(), 2); // Company and V UNO

    QList<DocumentSpace> listed;
    QVERIFY(spaces.list(&listed));
    QCOMPARE(listed.size(), 1);
    QCOMPARE(listed.first().vesselId, m_ownVesselId);

    // **Hidden, not deleted**: the rows are still there, so restoring the
    // vessel brings its documents back with it rather than leaving them
    // orphaned.
    QCOMPARE(rowCountOf(db, QStringLiteral("document_space")), 2);

    QVERIFY(vessels.restore(m_otherVesselId));
    QVERIFY(spaces.list(&listed));
    QCOMPARE(listed.size(), 2);
}

QTEST_MAIN(TestDocumentSpaces)
#include "tst_DocumentSpaces.moc"
