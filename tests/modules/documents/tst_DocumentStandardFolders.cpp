#include "DocumentHistoryTestSupport.h"

#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;

// **The standard vessel folder structure** (document-library-spec.md §2, §6).
//
// Where it is stored is the question this round had to answer: in a table of
// its own, `document_standard_folder`, rather than hard-coded in the program
// or written into a migration. The office edits it (§5), so it is data; and
// it is nested, so it is a table that references itself — which is also why
// the default structure is **seeded from code into an empty table** rather
// than inserted by migration 016: a migration must never be edited once it
// has been applied (CLAUDE.md §6.6), and the developer will want to change
// this structure.
//
// What must never happen is the dangerous half: Apply must add missing
// folders and must not move, rename or delete anything a ship has done with
// the ones it already has.
class TestDocumentStandardFolders : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void theDefaultStructureIsSeededOnceIntoAnEmptyTable();
    void aNewVesselLibraryGetsTheStandardFolders();
    void applyAddsOnlyMissingFoldersAndNothingTheSecondTime();
    void applyNeverMovesRenamesOrRestoresAFolder();
    void onlyTheOfficeMayChangeTheStructure();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }
    int          folderCount(const QString& vesselId, Stack& s);

    QString m_connectionName;
    QString m_vesselId;
    QString m_otherVesselId;
};

void TestDocumentStandardFolders::init()
{
    m_connectionName = QStringLiteral("docstdfolders_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));

    QSqlDatabase db = database();
    m_vesselId      = seedVessel(db, QStringLiteral("v1"), QStringLiteral("V UNO"),
                                 QStringLiteral("9074729"));
    m_otherVesselId = seedVessel(db, QStringLiteral("v2"), QStringLiteral("V TRE"),
                                 QStringLiteral("9074730"));
    QVERIFY(!m_vesselId.isEmpty());
    QVERIFY(!m_otherVesselId.isEmpty());
}

void TestDocumentStandardFolders::cleanup()
{
    closeDatabase(m_connectionName);
}

int TestDocumentStandardFolders::folderCount(const QString& vesselId, Stack& s)
{
    QList<DocumentFolder> listed;
    if (!s.folders.list(vesselId, &listed)) {
        return -1;
    }
    return listed.size();
}

void TestDocumentStandardFolders::theDefaultStructureIsSeededOnceIntoAnEmptyTable()
{
    Stack s(database(), officeContext());

    int created = 0;
    QVERIFY2(s.standardFolders.ensureSeeded(&created), qPrintable(s.standardFolders.errorString()));
    QVERIFY2(created > 0, "the default structure must not be empty");

    QList<DocumentStandardFolder> listed;
    QVERIFY(s.standardFolders.list(&listed));
    QCOMPARE(listed.size(), created);

    // Nested, which is the shape a ship's folders actually have — not a flat
    // list of names.
    bool someoneHasAParent = false;
    for (const DocumentStandardFolder& folder : listed) {
        if (!folder.isAtTopLevel()) {
            someoneHasAParent = true;
        }
    }
    QVERIFY2(someoneHasAParent, "the default structure is nested");

    // Seeded into an **empty** table only: the second start must not add the
    // defaults again over whatever the office has since made of them.
    QVERIFY(s.standardFolders.rename(listed.first().id, QStringLiteral("Renamed by office")));
    int again = 0;
    QVERIFY(s.standardFolders.ensureSeeded(&again));
    QCOMPARE(again, 0);

    QVERIFY(s.standardFolders.list(&listed));
    QCOMPARE(listed.size(), created);
}

void TestDocumentStandardFolders::aNewVesselLibraryGetsTheStandardFolders()
{
    Stack s(database(), officeContext());
    QVERIFY(s.standardFolders.ensureSeeded(nullptr));

    QList<DocumentStandardFolder> standard;
    QVERIFY(s.standardFolders.list(&standard));

    // §2: "new vessels automatically" — the module calls this every time the
    // screen opens, so a vessel added to the fleet since last time has its
    // folders without anybody pressing anything.
    int added = 0;
    QVERIFY2(s.standardApplier.applyToAllVessels(&added),
             qPrintable(s.standardApplier.errorString()));
    QCOMPARE(added, standard.size() * 2); // one set each for V UNO and V TRE

    QCOMPARE(folderCount(m_vesselId, s), standard.size());
    QCOMPARE(folderCount(m_otherVesselId, s), standard.size());

    // The Company library gets none of them: the structure is the *vessel*
    // standard (§2).
    QCOMPARE(folderCount(QString(), s), 0);

    // And each folder remembers which standard row it came from, which is
    // what makes "add only the missing ones" possible at all.
    QList<DocumentFolder> made;
    QVERIFY(s.folders.list(m_vesselId, &made));
    for (const DocumentFolder& folder : made) {
        QVERIFY2(folder.isFromStandardStructure(), qPrintable(folder.name));
    }
}

void TestDocumentStandardFolders::applyAddsOnlyMissingFoldersAndNothingTheSecondTime()
{
    Stack s(database(), officeContext());
    QVERIFY(s.standardFolders.ensureSeeded(nullptr));

    int first = 0;
    QVERIFY(s.standardApplier.applyTo(m_vesselId, &first));
    QVERIFY(first > 0);

    // Pressing Apply again is the ordinary case, not an edge case: §5 offers
    // it as a menu item, and the module runs it at every start.
    int second = 0;
    QVERIFY(s.standardApplier.applyTo(m_vesselId, &second));
    QCOMPARE(second, 0);
    QCOMPARE(folderCount(m_vesselId, s), first);

    // The office adds one folder to the structure; Apply adds exactly that
    // one and leaves the rest alone.
    QVERIFY(s.standardFolders.create(QString(), QStringLiteral("Cargo gear"), nullptr));
    int third = 0;
    QVERIFY(s.standardApplier.applyTo(m_vesselId, &third));
    QCOMPARE(third, 1);
    QCOMPARE(folderCount(m_vesselId, s), first + 1);
}

void TestDocumentStandardFolders::applyNeverMovesRenamesOrRestoresAFolder()
{
    Stack s(database(), officeContext());
    QVERIFY(s.standardFolders.ensureSeeded(nullptr));
    QVERIFY(s.standardApplier.applyTo(m_vesselId, nullptr));

    QList<DocumentFolder> made;
    QVERIFY(s.folders.list(m_vesselId, &made));
    QVERIFY(made.size() >= 3);

    // A folder with children to rename, and two without to move and delete:
    // deleting is refused while anything is inside, which is the folder
    // rule and not this one (tst_DocumentLibraryFolders covers it).
    QStringList parents;
    for (const DocumentFolder& folder : made) {
        if (!folder.parentId.isEmpty() && !parents.contains(folder.parentId)) {
            parents << folder.parentId;
        }
    }
    QStringList leaves;
    for (const DocumentFolder& folder : made) {
        if (!parents.contains(folder.id)) {
            leaves << folder.id;
        }
    }
    QVERIFY(!parents.isEmpty());
    QVERIFY(leaves.size() >= 2);

    // The ship renames one, moves another under it, and deletes a third.
    const QString renamed = parents.first();
    const QString moved   = leaves.first();
    const QString deleted = leaves.last();
    QVERIFY(s.folders.rename(renamed, QStringLiteral("Deck — ship's own name")));
    QVERIFY(s.folderMoves.moveTo(moved, renamed));
    QVERIFY(s.folderRemovals.softDelete(deleted));

    const int before = folderCount(m_vesselId, s);

    int added = 0;
    QVERIFY(s.standardApplier.applyTo(m_vesselId, &added));
    QCOMPARE(added, 0);
    QCOMPARE(folderCount(m_vesselId, s), before);

    // The ship's name and the ship's arrangement stand.
    std::optional<DocumentFolder> reread;
    QVERIFY(s.folders.findById(renamed, &reread));
    QCOMPARE(reread->name, QStringLiteral("Deck — ship's own name"));
    QVERIFY(s.folders.findById(moved, &reread));
    QCOMPARE(reread->parentId, renamed);

    // And the one the ship deleted is **not** put back. Deletion is soft
    // here (CLAUDE.md §6.4), so the row is still found and left alone —
    // which is the only way "adds missing folders only" can mean anything.
    QVERIFY(s.folders.findById(deleted, &reread));
    QVERIFY2(!reread.has_value(), "a folder the ship deleted must stay deleted");
}

void TestDocumentStandardFolders::onlyTheOfficeMayChangeTheStructure()
{
    QSqlDatabase db = database();

    Stack office(db, officeContext());
    QVERIFY(office.standardFolders.ensureSeeded(nullptr));

    QList<DocumentStandardFolder> standard;
    QVERIFY(office.standardFolders.list(&standard));
    QVERIFY(!standard.isEmpty());

    const InstallationContext context = vesselContext(m_vesselId, QStringLiteral("9074729"));
    Stack                     onBoard(db, context);

    // §5 does not offer the menu item on a vessel; §4 refuses the write even
    // so, because a rule a screen enforces is a rule one screen enforces.
    QVERIFY(!onBoard.standardFolders.create(QString(), QStringLiteral("Invented"), nullptr));
    QVERIFY2(onBoard.standardFolders.errorString().contains(QStringLiteral("office")),
             qPrintable(onBoard.standardFolders.errorString()));
    QVERIFY(!onBoard.standardFolders.rename(standard.first().id, QStringLiteral("Renamed")));
    QVERIFY(!onBoard.standardFolders.softDelete(standard.first().id));

    QList<DocumentStandardFolder> reread;
    QVERIFY(office.standardFolders.list(&reread));
    QCOMPARE(reread.size(), standard.size());
    QCOMPARE(reread.first().name, standard.first().name);

    // A vessel may still read it — and apply it to its own library, which is
    // how a ship that has just been given a new standard folder gets it
    // without the office doing anything.
    QVERIFY2(onBoard.standardApplier.applyTo(m_vesselId, nullptr),
             qPrintable(onBoard.standardApplier.errorString()));
    QCOMPARE(folderCount(m_vesselId, onBoard), standard.size());

    // But not to anybody else's library.
    QVERIFY(!onBoard.standardApplier.applyTo(m_otherVesselId, nullptr));
}

QTEST_MAIN(TestDocumentStandardFolders)
#include "tst_DocumentStandardFolders.moc"
