#include "DocumentHistoryTestSupport.h"

#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;

// **Which vessels a document applies to** (document-control-register-spec.md
// §5, §9): the whole fleet, every vessel of certain types, or vessels named
// one by one.
//
// The case the spec is most careful about is a vessel whose type nobody has
// filled in. It matches "All" and "named", and **no type at all** — because
// a ship quietly told that a chemical tanker manual applied to it, on the
// strength of an incomplete record, is the failure that matters here.
class TestDocumentAppliesTo : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // The domain rule, which the register, the overview and a future
    // distribution package all ask (§8).
    void allAppliesToEveryVessel();
    void typesApplyOnlyToAVesselOfThoseTypes();
    void namedVesselsApplyOnlyToThoseVessels();
    void aVesselWithNoTypeMatchesAllAndNamedButNoType();
    void theCodesRoundTrip();

    // What is stored.
    void aNewDocumentAppliesToTheWholeFleet();
    void savingTypesStoresTheTicksAndTheMode();
    void savingNamedVesselsStoresThem();
    void savingReplacesTheWholeSetRatherThanAddingToIt();
    void goingBackToAllLeavesNoTicksBehind();
    void theRegisterReadsTheSameAnswer();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    // A vessel of a given type, which is what §5's "every chemical tanker"
    // matches against.
    QString addVesselOfType(Stack& s, const QString& name, const QString& imoNumber,
                            const QString& typeId);

    QString m_connectionName;
};

void TestDocumentAppliesTo::init()
{
    m_connectionName = QStringLiteral("applies_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
}

void TestDocumentAppliesTo::cleanup()
{
    closeDatabase(m_connectionName);
}

QString TestDocumentAppliesTo::addVesselOfType(Stack& s, const QString& name,
                                               const QString& imoNumber,
                                               const QString& typeId)
{
    Vessel vessel;
    vessel.name         = name;
    vessel.imoNumber    = imoNumber;
    vessel.vesselTypeId = typeId;
    QString id;
    if (!s.vessels.create(vessel, &id)) {
        qWarning() << "could not create the vessel:" << s.vessels.errorString();
        return QString();
    }
    return id;
}

void TestDocumentAppliesTo::allAppliesToEveryVessel()
{
    // Including a vessel with no type, which is the reading of every document
    // written before anybody asked the question (migration 018's default).
    QVERIFY(appliesToVessel(AppliesTo::All, {}, {}, QStringLiteral("v1"),
                            QStringLiteral("tanker")));
    QVERIFY(appliesToVessel(AppliesTo::All, {}, {}, QStringLiteral("v1"), QString()));
}

void TestDocumentAppliesTo::typesApplyOnlyToAVesselOfThoseTypes()
{
    const QStringList ticked{QStringLiteral("chemical"), QStringLiteral("gas")};

    QVERIFY(appliesToVessel(AppliesTo::Types, ticked, {}, QStringLiteral("v1"),
                            QStringLiteral("chemical")));
    QVERIFY(appliesToVessel(AppliesTo::Types, ticked, {}, QStringLiteral("v2"),
                            QStringLiteral("gas")));
    QVERIFY(!appliesToVessel(AppliesTo::Types, ticked, {}, QStringLiteral("v3"),
                             QStringLiteral("bulker")));

    // Named vessels are not consulted in this mode: a document issued to
    // "every chemical tanker" means the type, whatever rows are beside it.
    QVERIFY(!appliesToVessel(AppliesTo::Types, ticked, {QStringLiteral("v3")},
                             QStringLiteral("v3"), QStringLiteral("bulker")));
}

void TestDocumentAppliesTo::namedVesselsApplyOnlyToThoseVessels()
{
    const QStringList named{QStringLiteral("v1"), QStringLiteral("v2")};

    QVERIFY(appliesToVessel(AppliesTo::Vessels, {}, named, QStringLiteral("v1"),
                            QStringLiteral("bulker")));
    QVERIFY(!appliesToVessel(AppliesTo::Vessels, {}, named, QStringLiteral("v9"),
                             QStringLiteral("bulker")));
}

void TestDocumentAppliesTo::aVesselWithNoTypeMatchesAllAndNamedButNoType()
{
    const QString noType;

    QVERIFY2(appliesToVessel(AppliesTo::All, {}, {}, QStringLiteral("v1"), noType),
             "§5: an incomplete vessel record still gets the fleet's documents");
    QVERIFY2(appliesToVessel(AppliesTo::Vessels, {}, {QStringLiteral("v1")},
                             QStringLiteral("v1"), noType),
             "§5: naming a vessel does not depend on its type being filled in");

    // The one that matters: not even an "all types" tick reaches it.
    QVERIFY2(!appliesToVessel(AppliesTo::Types, {QStringLiteral("chemical")}, {},
                              QStringLiteral("v1"), noType),
             "§5: a vessel with no type matches no type at all");
    QVERIFY2(!appliesToVessel(AppliesTo::Types,
                              {QStringLiteral("chemical"), QStringLiteral("bulker"),
                               QStringLiteral("gas")},
                              {}, QStringLiteral("v1"), noType),
             "§5: nor a mistaken tick of every type there is");
}

void TestDocumentAppliesTo::theCodesRoundTrip()
{
    // The stored code is what migration 018's CHECK allows, and nothing else:
    // a value this program cannot read back would be a document whose whole
    // answer is unreadable.
    QCOMPARE(appliesToCode(AppliesTo::All), QStringLiteral("ALL"));
    QCOMPARE(appliesToCode(AppliesTo::Types), QStringLiteral("TYPES"));
    QCOMPARE(appliesToCode(AppliesTo::Vessels), QStringLiteral("VESSELS"));

    QCOMPARE(appliesToFromCode(QStringLiteral("ALL")), AppliesTo::All);
    QCOMPARE(appliesToFromCode(QStringLiteral("TYPES")), AppliesTo::Types);
    QCOMPARE(appliesToFromCode(QStringLiteral("VESSELS")), AppliesTo::Vessels);

    // Anything else reads as All, which is the safe answer: a document shown
    // to everybody is a nuisance, a document shown to nobody is a hazard.
    QCOMPARE(appliesToFromCode(QStringLiteral("nonsense")), AppliesTo::All);
    QCOMPARE(appliesToFromCode(QString()), AppliesTo::All);
}

void TestDocumentAppliesTo::aNewDocumentAppliesToTheWholeFleet()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &documentId));

    DocumentAppliesToSet set;
    QVERIFY(s.appliesTo.setFor(documentId, AppliesTo::All, &set));
    QCOMPARE(set.mode, AppliesTo::All);
    QVERIFY(set.typeIds.isEmpty());
    QVERIFY(set.vesselIds.isEmpty());

    // And it matches a ship with no type filled in, which every ship is
    // until somebody does.
    QVERIFY(set.matches(QStringLiteral("v1"), QString()));
}

void TestDocumentAppliesTo::savingTypesStoresTheTicksAndTheMode()
{
    Stack s(database(), officeContext());

    QString chemicalId;
    QString bulkerId;
    QVERIFY(s.lookups.add(LookupList::vesselType(), QStringLiteral("Chemical tanker"),
                          &chemicalId));
    QVERIFY(s.lookups.add(LookupList::vesselType(), QStringLiteral("Bulk carrier"), &bulkerId));

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Cargo Manual"), SpaceKind::Manual, &documentId));

    DocumentControlWrites::Properties properties;
    properties.appliesTo = AppliesTo::Types;
    properties.typeIds   = {chemicalId};
    QVERIFY2(s.controlWrites.saveProperties(documentId, properties),
             qPrintable(s.controlWrites.errorString()));

    std::optional<DocumentSpace> document;
    QVERIFY(s.spaces.findById(documentId, &document));
    QVERIFY(document.has_value());
    QCOMPARE(document->appliesTo, AppliesTo::Types);

    DocumentAppliesToSet set;
    QVERIFY(s.appliesTo.setFor(documentId, document->appliesTo, &set));
    QCOMPARE(set.typeIds, QStringList{chemicalId});

    const QString chemicalShip = addVesselOfType(s, QStringLiteral("MV Chem"),
                                                 QStringLiteral("9111113"), chemicalId);
    QVERIFY(!chemicalShip.isEmpty());
    const QString bulker = addVesselOfType(s, QStringLiteral("MV Bulk"),
                                           QStringLiteral("9222223"), bulkerId);
    QVERIFY(!bulker.isEmpty());

    QVERIFY(set.matches(chemicalShip, chemicalId));
    QVERIFY(!set.matches(bulker, bulkerId));
}

void TestDocumentAppliesTo::savingNamedVesselsStoresThem()
{
    Stack s(database(), officeContext());

    const QString first  = addVesselOfType(s, QStringLiteral("MV One"),
                                           QStringLiteral("9111113"), QString());
    const QString second = addVesselOfType(s, QStringLiteral("MV Two"),
                                           QStringLiteral("9222223"), QString());
    QVERIFY(!first.isEmpty());
    QVERIFY(!second.isEmpty());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Special Orders"), SpaceKind::Collection,
                        &documentId));

    DocumentControlWrites::Properties properties;
    properties.appliesTo = AppliesTo::Vessels;
    properties.vesselIds = {first};
    QVERIFY(s.controlWrites.saveProperties(documentId, properties));

    DocumentAppliesToSet set;
    QVERIFY(s.appliesTo.setFor(documentId, AppliesTo::Vessels, &set));
    QCOMPARE(set.vesselIds, QStringList{first});
    QVERIFY(set.matches(first, QString()));
    QVERIFY(!set.matches(second, QString()));
}

void TestDocumentAppliesTo::savingReplacesTheWholeSetRatherThanAddingToIt()
{
    Stack s(database(), officeContext());

    QString chemicalId;
    QString gasId;
    QVERIFY(s.lookups.add(LookupList::vesselType(), QStringLiteral("Chemical tanker"),
                          &chemicalId));
    QVERIFY(s.lookups.add(LookupList::vesselType(), QStringLiteral("Gas carrier"), &gasId));

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Cargo Manual"), SpaceKind::Manual, &documentId));

    DocumentControlWrites::Properties first;
    first.appliesTo = AppliesTo::Types;
    first.typeIds   = {chemicalId};
    QVERIFY(s.controlWrites.saveProperties(documentId, first));

    DocumentControlWrites::Properties second;
    second.appliesTo = AppliesTo::Types;
    second.typeIds   = {gasId};
    QVERIFY(s.controlWrites.saveProperties(documentId, second));

    // §7: replaced as a set. The old tick is gone, not sitting beside the
    // new one — a document that applied to both would apply to a set nobody
    // chose.
    DocumentAppliesToSet set;
    QVERIFY(s.appliesTo.setFor(documentId, AppliesTo::Types, &set));
    QCOMPARE(set.typeIds, QStringList{gasId});
}

void TestDocumentAppliesTo::goingBackToAllLeavesNoTicksBehind()
{
    Stack s(database(), officeContext());

    QString typeId;
    QVERIFY(s.lookups.add(LookupList::vesselType(), QStringLiteral("Tug"), &typeId));

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Towing Manual"), SpaceKind::Manual, &documentId));

    DocumentControlWrites::Properties narrowed;
    narrowed.appliesTo = AppliesTo::Types;
    narrowed.typeIds   = {typeId};
    QVERIFY(s.controlWrites.saveProperties(documentId, narrowed));

    DocumentControlWrites::Properties widened;
    widened.appliesTo = AppliesTo::All;
    QVERIFY(s.controlWrites.saveProperties(documentId, widened));

    // "All" is said by the column, not by rows: a leftover tick would come
    // back the next time somebody chose Types in the dialog.
    DocumentAppliesToSet set;
    QVERIFY(s.appliesTo.setFor(documentId, AppliesTo::All, &set));
    QVERIFY(set.typeIds.isEmpty());

    QHash<QString, QStringList> byDocument;
    QVERIFY(s.appliesTo.allTypeIds(&byDocument));
    QVERIFY(byDocument.value(documentId).isEmpty());
}

void TestDocumentAppliesTo::theRegisterReadsTheSameAnswer()
{
    Stack s(database(), officeContext());

    QString typeId;
    QVERIFY(s.lookups.add(LookupList::vesselType(), QStringLiteral("Chemical tanker"), &typeId));

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Cargo Manual"), SpaceKind::Manual, &documentId));

    DocumentControlWrites::Properties properties;
    properties.appliesTo = AppliesTo::Types;
    properties.typeIds   = {typeId};
    QVERIFY(s.controlWrites.saveProperties(documentId, properties));

    // §8: the register asks the same domain function, so the "Applies to"
    // column and a future distribution package cannot disagree.
    std::optional<DocumentRegisterReader::Row> row;
    QVERIFY(s.registerReader.rowFor(documentId, QDate::currentDate(), &row));
    QVERIFY(row.has_value());
    QCOMPARE(row->appliesTo.mode, AppliesTo::Types);
    QCOMPARE(row->appliesTo.typeIds, QStringList{typeId});
    QVERIFY(row->appliesTo.matches(QStringLiteral("v1"), typeId));
    QVERIFY(!row->appliesTo.matches(QStringLiteral("v2"), QString()));
}

QTEST_MAIN(TestDocumentAppliesTo)
#include "tst_DocumentAppliesTo.moc"
