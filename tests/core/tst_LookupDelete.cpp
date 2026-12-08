#include "core/LookupItemRepository.h"
#include "core/LookupListDefaults.h"
#include "core/LookupReferences.h"
#include "VesselTestSupport.h"
#include "widgets/LookupListEditor.h"

#include <QListWidget>
#include <QPushButton>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QtTest>

using namespace VesselTestSupport;

// **Delete, for an entry nothing refers to**
// (documents-editor-redesign-spec.md §9.1).
//
// §9.1 is the first of the round's two fixes. The three editable lists could
// only ever retire an entry, which is right for a department a document still
// names and wrong for one that was typed by mistake: it sat in the list for
// ever, greyed, with no way out.
//
// The rule, and why each half of it matters:
//
//  - **in use → Retire only.** Deleting an entry a vessel, document, revision
//    or applies-to row names would leave that row pointing at nothing, and
//    the register and the history would read as blanks.
//  - **soft-deleted rows count as references.** A withdrawn revision still
//    names the change type it was published under. That is the one place in
//    this project where a query deliberately does not filter `is_deleted`.
//  - **not in use → Delete, soft** (CLAUDE.md §6.4), so the deletion
//    replicates to the other side like every other one.
//
// Where the references are is not one layer's business:
// `vessel.vessel_type_id` is core's and the other four are the documents
// module's, so each owner declares its own in `LookupReferences`. This suite
// declares them itself, which is also the proof that an owner's declaration
// is what makes its column count.
class TestLookupDelete : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // Core's own column, which LookupReferences declares for itself.
    void coreDeclaresTheVesselsOwnColumn();

    void anEntryNothingRefersToCanBeDeleted();
    void deletingIsSoft();

    void anEntryAVesselNamesCannotBeDeleted();
    void anEntryADocumentNamesCannotBeDeleted();
    void anEntryARevisionNamesCannotBeDeleted();
    void anEntryAnAppliesToRowNamesCannotBeDeleted();

    // §9.1: "including soft-deleted rows' references, which stay meaningful
    // for history".
    void aSoftDeletedRowStillCountsAsAReference();

    // §9.1: the button, and the reason it gives when it is greyed.
    void theDeleteButtonIsOfferedOnlyForAnUnusedEntry();
    void theGreyedButtonSaysWhy();
    void aVesselInstallationIsOfferedNoDeleteAtAll();

private:
    QSqlDatabase& database()
    {
        m_database = QSqlDatabase::database(m_connectionName);
        return m_database;
    }

    QSqlDatabase m_database;

    InstallationContext office();
    InstallationContext vessel();

    // The id of the first entry of a list, seeded.
    QString firstEntryOf(LookupItemRepository& lookups, const QString& listKey);

    // Writes one row of `table` whose `column` names `itemId`. Enough of a
    // row to satisfy the audit columns every table carries (CLAUDE.md §6.5).
    bool referFromVessel(const QString& itemId);
    bool referFromDocument(const QString& itemId);
    bool referFromRevision(const QString& itemId);
    bool referFromAppliesTo(const QString& itemId, bool softDeleted = false);

    QString m_connectionName;
};

InstallationContext TestLookupDelete::office()
{
    InstallationRecord record;
    record.mode   = InstallationMode::Office;
    record.nodeId = QStringLiteral("OFFICE");
    return InstallationContext(record);
}

InstallationContext TestLookupDelete::vessel()
{
    InstallationRecord record;
    record.mode     = InstallationMode::Vessel;
    record.nodeId   = QStringLiteral("VESSEL-9999999");
    record.vesselId = QStringLiteral("a-vessel");
    return InstallationContext(record);
}

void TestLookupDelete::init()
{
    m_connectionName = QStringLiteral("lookupdelete_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));

    // The documents module declares these when it is constructed; this suite
    // does not build the module, so it says the same thing itself. Declaring
    // twice is harmless, which is what lets both be true at once.
    LookupReferences::shared().declare(QStringLiteral("document_space"),
                                       QStringLiteral("owner_department_id"));
    LookupReferences::shared().declare(QStringLiteral("document_applies_to"),
                                       QStringLiteral("vessel_type_id"));
    LookupReferences::shared().declare(QStringLiteral("document_space_revision"),
                                       QStringLiteral("change_type_id"));
    LookupReferences::shared().declare(QStringLiteral("document_page_revision"),
                                       QStringLiteral("change_type_id"));
}

void TestLookupDelete::cleanup()
{
    closeDatabase(m_connectionName);
}

QString TestLookupDelete::firstEntryOf(LookupItemRepository& lookups, const QString& listKey)
{
    QList<LookupItem> items;
    if (!lookups.list(listKey, &items) || items.isEmpty()) {
        return QString();
    }
    return items.first().id;
}

bool TestLookupDelete::referFromVessel(const QString& itemId)
{
    QSqlQuery query(database());
    query.prepare(QStringLiteral(
        "INSERT INTO vessel (id, name, imo_number, vessel_type_id, created_at, created_by,"
        " updated_at, updated_by, is_deleted, origin_node, revision)"
        " VALUES ('v1', 'Test Ship', '1234567', ?, '2026-01-01T00:00:00Z', 'test',"
        " '2026-01-01T00:00:00Z', 'test', 0, 'OFFICE', 1)"));
    query.addBindValue(itemId);
    return query.exec();
}

bool TestLookupDelete::referFromDocument(const QString& itemId)
{
    QSqlQuery query(database());
    query.prepare(QStringLiteral(
        "INSERT INTO document_space (id, vessel_id, name, kind, owner_department_id,"
        " created_at, created_by, updated_at, updated_by, is_deleted, origin_node, revision)"
        " VALUES ('d1', NULL, 'Deck Manual', 'MANUAL', ?, '2026-01-01T00:00:00Z', 'test',"
        " '2026-01-01T00:00:00Z', 'test', 0, 'OFFICE', 1)"));
    query.addBindValue(itemId);
    return query.exec();
}

bool TestLookupDelete::referFromRevision(const QString& itemId)
{
    QSqlQuery query(database());
    query.prepare(QStringLiteral(
        "INSERT INTO document_space_revision (id, space_id, number, note, change_type_id,"
        " created_at, created_by, updated_at, updated_by, is_deleted, origin_node, revision)"
        " VALUES ('r1', 'd1', 1, 'First', ?, '2026-01-01T00:00:00Z', 'test',"
        " '2026-01-01T00:00:00Z', 'test', 0, 'OFFICE', 1)"));
    query.addBindValue(itemId);
    return query.exec();
}

bool TestLookupDelete::referFromAppliesTo(const QString& itemId, bool softDeleted)
{
    QSqlQuery query(database());
    query.prepare(QStringLiteral(
        "INSERT INTO document_applies_to (id, document_id, vessel_type_id, vessel_id,"
        " created_at, created_by, updated_at, updated_by, is_deleted, origin_node, revision)"
        " VALUES ('a1', 'd1', ?, NULL, '2026-01-01T00:00:00Z', 'test',"
        " '2026-01-01T00:00:00Z', 'test', ?, 'OFFICE', 1)"));
    query.addBindValue(itemId);
    query.addBindValue(softDeleted ? 1 : 0);
    return query.exec();
}

void TestLookupDelete::coreDeclaresTheVesselsOwnColumn()
{
    bool found = false;
    for (const LookupReferences::Column& column : LookupReferences::shared().declared()) {
        found = found
                || (column.table == QStringLiteral("vessel")
                    && column.column == QStringLiteral("vessel_type_id"));
    }
    // Core's own table, declared by LookupReferences itself rather than by
    // anybody calling in: the vessel record is core's (CLAUDE.md §5).
    QVERIFY(found);
}

void TestLookupDelete::anEntryNothingRefersToCanBeDeleted()
{
    LookupItemRepository lookups(database(), office());
    QVERIFY(lookups.ensureSeeded(LookupList::vesselType(),
                                 LookupListDefaults::vesselTypes()));

    const QString id = firstEntryOf(lookups, LookupList::vesselType());
    QVERIFY(!id.isEmpty());

    bool inUse = true;
    QVERIFY(lookups.isInUse(id, &inUse));
    QVERIFY2(!inUse, "nothing has been written that names it");
    QVERIFY2(lookups.remove(id), qPrintable(lookups.errorString()));

    QStringList left;
    QList<LookupItem> items;
    QVERIFY(lookups.list(LookupList::vesselType(), &items, /*includeRetired=*/true));
    for (const LookupItem& item : items) {
        left.append(item.id);
    }
    QVERIFY2(!left.contains(id), "and it is out of the list, retired ones included");
}

void TestLookupDelete::deletingIsSoft()
{
    LookupItemRepository lookups(database(), office());
    QVERIFY(lookups.ensureSeeded(LookupList::vesselType(),
                                 LookupListDefaults::vesselTypes()));
    const QString id = firstEntryOf(lookups, LookupList::vesselType());
    QVERIFY(lookups.remove(id));

    // CLAUDE.md §6.4: soft delete only — the row is still there, marked, so
    // the deletion can replicate to the other side.
    QSqlQuery query(database());
    query.prepare(QStringLiteral("SELECT is_deleted FROM lookup_item WHERE id = ?"));
    query.addBindValue(id);
    QVERIFY(query.exec());
    QVERIFY2(query.next(), "the row was not deleted with DELETE FROM");
    QCOMPARE(query.value(0).toInt(), 1);
}

void TestLookupDelete::anEntryAVesselNamesCannotBeDeleted()
{
    LookupItemRepository lookups(database(), office());
    QVERIFY(lookups.ensureSeeded(LookupList::vesselType(),
                                 LookupListDefaults::vesselTypes()));
    const QString id = firstEntryOf(lookups, LookupList::vesselType());
    QVERIFY(referFromVessel(id));

    bool inUse = false;
    QVERIFY(lookups.isInUse(id, &inUse));
    QVERIFY(inUse);
    QVERIFY2(!lookups.remove(id), "a vessel's type cannot be taken out from under it");
    QVERIFY2(lookups.errorString().contains(QStringLiteral("Retire")),
             qPrintable(lookups.errorString()));

    // And retiring is still offered, which is §4's answer for an entry in use.
    QVERIFY(lookups.setRetired(id, true));
}

void TestLookupDelete::anEntryADocumentNamesCannotBeDeleted()
{
    LookupItemRepository lookups(database(), office());
    QVERIFY(lookups.ensureSeeded(
        LookupList::documentDepartment(),
        LookupListDefaults::documentDepartments()));
    const QString id = firstEntryOf(lookups, LookupList::documentDepartment());
    QVERIFY(referFromDocument(id));

    bool inUse = false;
    QVERIFY(lookups.isInUse(id, &inUse));
    QVERIFY2(inUse, "the owning department of a document");
    QVERIFY(!lookups.remove(id));
}

void TestLookupDelete::anEntryARevisionNamesCannotBeDeleted()
{
    LookupItemRepository lookups(database(), office());
    QVERIFY(lookups.ensureSeeded(
        LookupList::documentChangeType(),
        LookupListDefaults::documentChangeTypes()));
    const QString department = firstEntryOf(lookups, LookupList::documentChangeType());
    QVERIFY(referFromDocument(QString())); // a document for the revision to belong to
    QVERIFY(referFromRevision(department));

    bool inUse = false;
    QVERIFY(lookups.isInUse(department, &inUse));
    QVERIFY2(inUse, "the change type a revision was published under");
    QVERIFY(!lookups.remove(department));
}

void TestLookupDelete::anEntryAnAppliesToRowNamesCannotBeDeleted()
{
    LookupItemRepository lookups(database(), office());
    QVERIFY(lookups.ensureSeeded(LookupList::vesselType(),
                                 LookupListDefaults::vesselTypes()));
    const QString id = firstEntryOf(lookups, LookupList::vesselType());
    QVERIFY(referFromDocument(QString()));
    QVERIFY(referFromAppliesTo(id));

    bool inUse = false;
    QVERIFY(lookups.isInUse(id, &inUse));
    QVERIFY2(inUse, "a vessel type a document is issued to");
    QVERIFY(!lookups.remove(id));
}

void TestLookupDelete::aSoftDeletedRowStillCountsAsAReference()
{
    LookupItemRepository lookups(database(), office());
    QVERIFY(lookups.ensureSeeded(LookupList::vesselType(),
                                 LookupListDefaults::vesselTypes()));
    const QString id = firstEntryOf(lookups, LookupList::vesselType());
    QVERIFY(referFromDocument(QString()));
    QVERIFY(referFromAppliesTo(id, /*softDeleted=*/true));

    bool inUse = false;
    QVERIFY(lookups.isInUse(id, &inUse));

    // §9.1: "including soft-deleted rows' references, which stay meaningful
    // for history". A withdrawn applies-to row still says what the document
    // was once issued to, and that reading has to go on working.
    QVERIFY2(inUse, "a soft-deleted row is still a row that names this entry");
    QVERIFY(!lookups.remove(id));
}

void TestLookupDelete::theDeleteButtonIsOfferedOnlyForAnUnusedEntry()
{
    LookupItemRepository lookups(database(), office());
    QVERIFY(lookups.ensureSeeded(LookupList::vesselType(),
                                 LookupListDefaults::vesselTypes()));

    LookupListEditor editor(lookups, LookupList::vesselType(),
                            QStringLiteral("vessel type"), /*editable=*/true);
    auto* deleteButton = editor.findChild<QPushButton*>(
        LookupList::vesselType() + QStringLiteral("DeleteButton"));
    auto* list = editor.findChild<QListWidget*>(
        LookupList::vesselType() + QStringLiteral("ListWidget"));
    QVERIFY(deleteButton != nullptr);
    QVERIFY(list != nullptr);
    QVERIFY(list->count() > 1);

    list->setCurrentRow(0);
    QVERIFY2(deleteButton->isEnabled(), "nothing names the first entry yet");

    // Now something does.
    QVERIFY(referFromVessel(editor.entries().first().id));
    list->setCurrentRow(1);
    list->setCurrentRow(0); // back, so the question is asked again
    QVERIFY2(!deleteButton->isEnabled(), "§9.1: anything in use can only be retired");
}

void TestLookupDelete::theGreyedButtonSaysWhy()
{
    LookupItemRepository lookups(database(), office());
    QVERIFY(lookups.ensureSeeded(LookupList::vesselType(),
                                 LookupListDefaults::vesselTypes()));

    LookupListEditor editor(lookups, LookupList::vesselType(),
                            QStringLiteral("vessel type"), /*editable=*/true);
    auto* deleteButton = editor.findChild<QPushButton*>(
        LookupList::vesselType() + QStringLiteral("DeleteButton"));
    auto* list = editor.findChild<QListWidget*>(
        LookupList::vesselType() + QStringLiteral("ListWidget"));

    QVERIFY(referFromVessel(editor.entries().first().id));
    list->setCurrentRow(1);
    list->setCurrentRow(0);

    // §9.1: "the button explains why when greyed." A dead button with no
    // explanation is the thing that sent the developer looking for a bug.
    QVERIFY2(deleteButton->toolTip().contains(QStringLiteral("in use")),
             qPrintable(deleteButton->toolTip()));
    QVERIFY2(deleteButton->toolTip().contains(QStringLiteral("Retire")),
             qPrintable(deleteButton->toolTip()));
}

void TestLookupDelete::aVesselInstallationIsOfferedNoDeleteAtAll()
{
    {
        LookupItemRepository seeding(database(), office());
        QVERIFY(seeding.ensureSeeded(LookupList::vesselType(),
                                     LookupListDefaults::vesselTypes()));
    }

    LookupItemRepository lookups(database(), vessel());
    LookupListEditor     editor(lookups, LookupList::vesselType(),
                            QStringLiteral("vessel type"), /*editable=*/false);
    auto* deleteButton = editor.findChild<QPushButton*>(
        LookupList::vesselType() + QStringLiteral("DeleteButton"));
    auto* list = editor.findChild<QListWidget*>(
        LookupList::vesselType() + QStringLiteral("ListWidget"));
    QVERIFY(deleteButton != nullptr);
    QVERIFY(list != nullptr);

    list->setCurrentRow(0);
    // §4: the lists are kept at the office. The repository refuses the write
    // as well, so the greyed button is a courtesy and not the rule.
    QVERIFY(!deleteButton->isEnabled());
    QVERIFY(!lookups.remove(editor.entries().first().id));
}

QTEST_MAIN(TestLookupDelete)
#include "tst_LookupDelete.moc"
