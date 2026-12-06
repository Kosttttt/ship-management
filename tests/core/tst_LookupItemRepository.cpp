#include "core/LookupItemRepository.h"
#include "core/LookupListDefaults.h"
#include "VesselTestSupport.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QtTest>

using namespace VesselTestSupport;

// The three editable short lists (document-control-register-spec.md §4, §9):
// vessel types, owner departments and change types, all in one `lookup_item`
// table and all with the same five rules — seeded once, arranged by hand,
// renamed everywhere at once, retired rather than deleted, and office only.
//
// Every case runs against a temporary in-memory database with the real
// migrations applied (CLAUDE.md §10.1).
class TestLookupItemRepository : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void seedsTheDefaultsIntoAnEmptyList();
    void doesNotSeedTwice();
    void doesNotSeedAListThatHasOnlyRetiredEntries();
    void seedsEachListSeparately();

    void addsAtTheEndAndKeepsTheOrder();
    void movesAnEntryAmongItsNeighbours();
    void renameChangesTheNameEverywhere();

    void retiringHidesAnEntryFromNewChoices();
    void retiringKeepsTheEntryForWhatAlreadyNamesIt();
    void retiringCanBeUndone();

    void aVesselInstallationMayReadTheLists();
    void aVesselInstallationIsRefusedEveryWrite();
    void aVesselInstallationSeedsNothing();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    InstallationContext office();
    InstallationContext vessel();

    QStringList namesIn(LookupItemRepository& lookups, const QString& listKey,
                        bool includeRetired = false);

    QString m_connectionName;
};

InstallationContext TestLookupItemRepository::office()
{
    InstallationRecord record;
    record.mode   = InstallationMode::Office;
    record.nodeId = QStringLiteral("OFFICE");
    return InstallationContext(record);
}

InstallationContext TestLookupItemRepository::vessel()
{
    InstallationRecord record;
    record.mode     = InstallationMode::Vessel;
    record.nodeId   = QStringLiteral("VESSEL-9111111");
    record.vesselId = QStringLiteral("vessel-1");
    return InstallationContext(record);
}

QStringList TestLookupItemRepository::namesIn(LookupItemRepository& lookups,
                                              const QString& listKey, bool includeRetired)
{
    QList<LookupItem> items;
    if (!lookups.list(listKey, &items, includeRetired)) {
        return {QStringLiteral("** %1").arg(lookups.errorString())};
    }
    QStringList names;
    for (const LookupItem& item : items) {
        names << item.name;
    }
    return names;
}

void TestLookupItemRepository::init()
{
    m_connectionName = QStringLiteral("lookup_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
}

void TestLookupItemRepository::cleanup()
{
    closeDatabase(m_connectionName);
}

void TestLookupItemRepository::seedsTheDefaultsIntoAnEmptyList()
{
    QSqlDatabase         db = database();
    LookupItemRepository lookups(db, office());

    // §4: nothing is seeded by migration 017 — the list starts genuinely
    // empty, so that a seeded row can carry this node's origin_node.
    QCOMPARE(namesIn(lookups, LookupList::vesselType()).size(), 0);

    QVERIFY2(lookups.ensureSeeded(LookupList::vesselType(),
                                  LookupListDefaults::vesselTypes()),
             qPrintable(lookups.errorString()));

    // In the order §4 lists them, not alphabetically: "Bulk carrier" comes
    // first because it is the common answer.
    QCOMPARE(namesIn(lookups, LookupList::vesselType()),
             LookupListDefaults::vesselTypes());
}

void TestLookupItemRepository::doesNotSeedTwice()
{
    QSqlDatabase         db = database();
    LookupItemRepository lookups(db, office());

    QVERIFY(lookups.ensureSeeded(LookupList::documentDepartment(),
                                 LookupListDefaults::documentDepartments()));

    // The office makes the list its own: one entry renamed, one retired, one
    // of its own added.
    QList<LookupItem> items;
    QVERIFY(lookups.list(LookupList::documentDepartment(), &items));
    QVERIFY(!items.isEmpty());
    QVERIFY(lookups.rename(items.first().id, QStringLiteral("Marine Ops")));
    QVERIFY(lookups.setRetired(items.last().id, true));
    QVERIFY(lookups.add(LookupList::documentDepartment(), QStringLiteral("Newbuilding")));

    // A later start-up seeds again, which is what the module does every time
    // its screen opens.
    QVERIFY(lookups.ensureSeeded(LookupList::documentDepartment(),
                                 LookupListDefaults::documentDepartments()));

    const QStringList after = namesIn(lookups, LookupList::documentDepartment(), true);
    QVERIFY2(after.contains(QStringLiteral("Marine Ops")),
             "§4: a later seed must not undo the office's rename");
    QVERIFY2(after.contains(QStringLiteral("Newbuilding")),
             "§4: nor drop what the office added");
    QCOMPARE(after.size(), LookupListDefaults::documentDepartments().size() + 1);
}

void TestLookupItemRepository::doesNotSeedAListThatHasOnlyRetiredEntries()
{
    QSqlDatabase         db = database();
    LookupItemRepository lookups(db, office());

    QVERIFY(lookups.add(LookupList::documentChangeType(), QStringLiteral("Only one")));
    QList<LookupItem> items;
    QVERIFY(lookups.list(LookupList::documentChangeType(), &items));
    QCOMPARE(items.size(), 1);
    QVERIFY(lookups.setRetired(items.first().id, true));

    QVERIFY(lookups.ensureSeeded(LookupList::documentChangeType(),
                                 LookupListDefaults::documentChangeTypes()));

    // §4: "a list that has ever had a row (retired ones count) is left
    // exactly as it is". Seeding here would put the defaults beside an entry
    // the office deliberately took out of use.
    QCOMPARE(namesIn(lookups, LookupList::documentChangeType(), true).size(), 1);
}

void TestLookupItemRepository::seedsEachListSeparately()
{
    QSqlDatabase         db = database();
    LookupItemRepository lookups(db, office());

    QVERIFY(lookups.add(LookupList::vesselType(), QStringLiteral("Ferry")));
    QVERIFY(lookups.ensureSeeded(LookupList::vesselType(),
                                 LookupListDefaults::vesselTypes()));
    QVERIFY(lookups.ensureSeeded(LookupList::documentChangeType(),
                                 LookupListDefaults::documentChangeTypes()));

    // One full list beside one the office had already started: the lists are
    // independent, which is the whole reason list_key exists (§7).
    QCOMPARE(namesIn(lookups, LookupList::vesselType()),
             QStringList{QStringLiteral("Ferry")});
    QCOMPARE(namesIn(lookups, LookupList::documentChangeType()),
             LookupListDefaults::documentChangeTypes());
}

void TestLookupItemRepository::addsAtTheEndAndKeepsTheOrder()
{
    QSqlDatabase         db = database();
    LookupItemRepository lookups(db, office());

    for (const QString& name : {QStringLiteral("First"), QStringLiteral("Second"),
                                QStringLiteral("Third")}) {
        QVERIFY2(lookups.add(LookupList::vesselType(), name), qPrintable(lookups.errorString()));
    }

    QCOMPARE(namesIn(lookups, LookupList::vesselType()),
             (QStringList{QStringLiteral("First"), QStringLiteral("Second"),
                          QStringLiteral("Third")}));
}

void TestLookupItemRepository::movesAnEntryAmongItsNeighbours()
{
    QSqlDatabase         db = database();
    LookupItemRepository lookups(db, office());

    QString secondId;
    QVERIFY(lookups.add(LookupList::vesselType(), QStringLiteral("First")));
    QVERIFY(lookups.add(LookupList::vesselType(), QStringLiteral("Second"), &secondId));
    QVERIFY(lookups.add(LookupList::vesselType(), QStringLiteral("Third")));

    QVERIFY2(lookups.move(secondId, true), qPrintable(lookups.errorString()));
    QCOMPARE(namesIn(lookups, LookupList::vesselType()),
             (QStringList{QStringLiteral("Second"), QStringLiteral("First"),
                          QStringLiteral("Third")}));

    QVERIFY(lookups.move(secondId, false));
    QVERIFY(lookups.move(secondId, false));
    QCOMPARE(namesIn(lookups, LookupList::vesselType()),
             (QStringList{QStringLiteral("First"), QStringLiteral("Third"),
                          QStringLiteral("Second")}));

    // At the end it has nowhere further to go, and saying so is not an error.
    QVERIFY(lookups.move(secondId, false));
    QCOMPARE(namesIn(lookups, LookupList::vesselType()).last(), QStringLiteral("Second"));
}

void TestLookupItemRepository::renameChangesTheNameEverywhere()
{
    QSqlDatabase         db = database();
    LookupItemRepository lookups(db, office());

    QString id;
    QVERIFY(lookups.add(LookupList::documentChangeType(), QStringLiteral("Periodc review"), &id));
    QVERIFY2(lookups.rename(id, QStringLiteral("Periodic review")),
             qPrintable(lookups.errorString()));

    // §4: renaming is for fixing a spelling, and there is one row holding the
    // name — so a published revision that names this change type reads the
    // corrected spelling too. namesFor() is what those screens use.
    QHash<QString, QString> names;
    QVERIFY(lookups.namesFor(LookupList::documentChangeType(), &names));
    QCOMPARE(names.value(id), QStringLiteral("Periodic review"));
}

void TestLookupItemRepository::retiringHidesAnEntryFromNewChoices()
{
    QSqlDatabase         db = database();
    LookupItemRepository lookups(db, office());

    QString id;
    QVERIFY(lookups.add(LookupList::documentDepartment(), QStringLiteral("Chartering"), &id));
    QVERIFY(lookups.add(LookupList::documentDepartment(), QStringLiteral("Marine")));

    QVERIFY2(lookups.setRetired(id, true), qPrintable(lookups.errorString()));

    // What a drop-down offering a new choice asks for.
    QCOMPARE(namesIn(lookups, LookupList::documentDepartment()),
             QStringList{QStringLiteral("Marine")});
}

void TestLookupItemRepository::retiringKeepsTheEntryForWhatAlreadyNamesIt()
{
    QSqlDatabase         db = database();
    LookupItemRepository lookups(db, office());

    QString id;
    QVERIFY(lookups.add(LookupList::documentDepartment(), QStringLiteral("Chartering"), &id));
    QVERIFY(lookups.setRetired(id, true));

    // **Retired, not deleted.** The row is still there, still named, and
    // still reachable by the id a document stores (§4) — so a document owned
    // by Chartering goes on saying Chartering.
    QCOMPARE(namesIn(lookups, LookupList::documentDepartment(), true),
             QStringList{QStringLiteral("Chartering")});

    QHash<QString, QString> names;
    QVERIFY(lookups.namesFor(LookupList::documentDepartment(), &names));
    QCOMPARE(names.value(id), QStringLiteral("Chartering"));

    QList<LookupItem> items;
    QVERIFY(lookups.list(LookupList::documentDepartment(), &items, true));
    QCOMPARE(items.size(), 1);
    QVERIFY2(items.first().isRetired, "retired is asked as a question, not read off a date");

    // And nothing was soft deleted, which would have been the wrong tool: a
    // row nobody may choose any more is not a row nobody ever chose (017).
    QSqlQuery query(db);
    QVERIFY(query.exec(QStringLiteral("SELECT is_deleted FROM lookup_item")));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toInt(), 0);
}

void TestLookupItemRepository::retiringCanBeUndone()
{
    QSqlDatabase         db = database();
    LookupItemRepository lookups(db, office());

    QString id;
    QVERIFY(lookups.add(LookupList::vesselType(), QStringLiteral("Tug"), &id));
    QVERIFY(lookups.setRetired(id, true));
    QCOMPARE(namesIn(lookups, LookupList::vesselType()).size(), 0);

    QVERIFY(lookups.setRetired(id, false));
    QCOMPARE(namesIn(lookups, LookupList::vesselType()),
             QStringList{QStringLiteral("Tug")});
}

void TestLookupItemRepository::aVesselInstallationMayReadTheLists()
{
    QSqlDatabase db = database();
    {
        LookupItemRepository officeLookups(db, office());
        QVERIFY(officeLookups.ensureSeeded(LookupList::documentChangeType(),
                                           LookupListDefaults::documentChangeTypes()));
    }

    LookupItemRepository onBoard(db, vessel());

    // §4: a vessel reads the lists. It has to — every document it receives
    // names a change type, and a ship that could not read the list could not
    // show its own revision line.
    QCOMPARE(namesIn(onBoard, LookupList::documentChangeType()),
             LookupListDefaults::documentChangeTypes());
}

void TestLookupItemRepository::aVesselInstallationIsRefusedEveryWrite()
{
    QSqlDatabase db = database();
    QString      id;
    {
        LookupItemRepository officeLookups(db, office());
        QVERIFY(officeLookups.add(LookupList::vesselType(), QStringLiteral("Tug"), &id));
    }

    LookupItemRepository onBoard(db, vessel());

    // §4: refused **in the repository**, not by greying a button — the same
    // reasoning CLAUDE.md §3 gives for putting the vessel filter there. A
    // second screen, an import or a future package cannot get round it.
    QVERIFY2(!onBoard.add(LookupList::vesselType(), QStringLiteral("Barge")),
             "a vessel may not add to the office's list");
    QVERIFY(!onBoard.errorString().isEmpty());
    QVERIFY2(!onBoard.rename(id, QStringLiteral("Harbour tug")), "nor rename");
    QVERIFY2(!onBoard.setRetired(id, true), "nor retire");
    QVERIFY2(!onBoard.move(id, true), "nor rearrange");

    // And nothing was written: a refusal that half-wrote would be worse than
    // no refusal at all.
    LookupItemRepository officeLookups(db, office());
    QCOMPARE(namesIn(officeLookups, LookupList::vesselType(), true),
             QStringList{QStringLiteral("Tug")});
}

void TestLookupItemRepository::aVesselInstallationSeedsNothing()
{
    QSqlDatabase         db = database();
    LookupItemRepository onBoard(db, vessel());

    // Succeeds and does nothing: a vessel start-up has no business inventing
    // the office's lists, and failing here would make every start-up on board
    // log a warning about a list it is not allowed to have.
    QVERIFY2(onBoard.ensureSeeded(LookupList::vesselType(),
                                 LookupListDefaults::vesselTypes()),
             qPrintable(onBoard.errorString()));
    QCOMPARE(namesIn(onBoard, LookupList::vesselType(), true).size(), 0);
}

QTEST_MAIN(TestLookupItemRepository)
#include "tst_LookupItemRepository.moc"
