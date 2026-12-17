#include "CertificateTestSupport.h"

#include "core/AppSettingRepository.h"
#include "modules/certificates/data/CertificateAttachmentRepository.h"
#include "modules/certificates/data/CertificateExtensionRepository.h"
#include "modules/certificates/data/CertificateRepository.h"
#include "modules/certificates/data/EndorsementRepository.h"
#include "modules/certificates/service/CertificateListRows.h"

#include <QtTest>

using namespace CertificateTestSupport;

// The service decides which rows the list shows and what each tab's number
// and mark are, in one pass. No widgets here — that is the point of this
// living in the service layer (CLAUDE.md §4 rule 3).
//
// certificate-category-tabs-spec §4 and §5 for the tabs; and since
// certificate-updates-spec.md §1 and §2, also the search box and the Status
// and Document drop-downs, because all four narrow the same list and all four
// have to combine.
class TestCertificateListRows : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void allReturnsEveryCategory();
    void aCategoryReturnsOnlyThatCategory();
    void anEmptyCategoryReturnsNothingAndStillHasATab();

    void thereIsAlwaysOneTallyPerTabInDisplayOrder();
    void countsAreTheSameWhicheverTabIsSelected();
    void countsDoNotFollowTheFilters();

    void aCategoryWithAnExpiredCertificateNeedsAttention();
    void anAllValidCategoryDoesNotNeedAttention();
    void marksFollowTheVesselNotTheFilters();

    void aVesselThatCannotBeReadStillReturnsFiveTabs();

    // certificate-updates-spec.md §2: every Status entry on a hand-built set.
    void theStatusFilterKeepsOnlyWhatItNames();

    // §2: Document, from the one-query vessel read.
    void theDocumentFilterSplitsTheList();
    void aRowCarriesWhenItsDocumentWasAttached();

    // §1 and §2: the search narrows, and the filters combine.
    void theSearchNarrowsTheList();
    void theSearchCombinesWithTheCategoryAndTheStatus();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    // Three statutory, two class, one equipment, none "other". The expiring
    // one is statutory, so exactly one category needs attention.
    void seedFleet();

    // Everything build() needs, built once per test.
    //
    // A struct rather than six locals repeated in every test, the same shape
    // AttachmentFixture already uses in CertificateTestSupport.h:
    // CertificateListRows holds references to all five repositories, so they
    // have to live somewhere that outlives it — which a helper *function*
    // returning one could not arrange.
    struct Source {
        explicit Source(QSqlDatabase& db)
            : certificates(db, officeContext())
            , endorsements(db, officeContext())
            , extensions(db, officeContext())
            , attachments(db, officeContext())
            , appSettings(db)
            , rows(certificates, endorsements, extensions, attachments, appSettings)
        {
        }

        CertificateRepository           certificates;
        EndorsementRepository           endorsements;
        CertificateExtensionRepository  extensions;
        CertificateAttachmentRepository attachments;
        AppSettingRepository            appSettings;

        // Declared last, so the five above are alive by the time it binds to
        // them.
        CertificateListRows rows;
    };

    static const CertificateListRows::CategoryTally& tallyOf(
        const QList<CertificateListRows::CategoryTally>& tallies, CertificateCategory category)
    {
        for (const CertificateListRows::CategoryTally& tally : tallies) {
            if (tally.category == category) {
                return tally;
            }
        }
        static const CertificateListRows::CategoryTally kMissing;
        return kMissing;
    }

    // The criteria a test means when it only cares about one of them.
    static CertificateListCriteria onCategory(CertificateCategory category)
    {
        CertificateListCriteria criteria;
        criteria.category = category;
        return criteria;
    }

    static CertificateListCriteria onStatus(CertificateStatusFilter status)
    {
        CertificateListCriteria criteria;
        criteria.status = status;
        return criteria;
    }

    static QStringList namesOf(const QList<CertificateListRows::Row>& rows)
    {
        QStringList names;
        for (const CertificateListRows::Row& row : rows) {
            names.append(row.certificate.name);
        }
        names.sort();
        return names;
    }

    static QDate today() { return QDate(2026, 6, 1); }

    QString m_connectionName;
    QString m_vesselId;
};

void TestCertificateListRows::init()
{
    m_connectionName = QStringLiteral("listrows_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));

    QSqlDatabase db = database();
    m_vesselId      = seedVessel(db, QStringLiteral("v1"), QStringLiteral("MV Alpha"),
                                 QStringLiteral("9074729"));
    QVERIFY(!m_vesselId.isEmpty());
}

void TestCertificateListRows::cleanup()
{
    closeDatabase(m_connectionName);
}

void TestCertificateListRows::seedFleet()
{
    QSqlDatabase db = database();

    // Well in the future, so these are plainly Valid on today().
    const QDate issued = QDate(2026, 1, 1);
    const QDate safe   = QDate(2031, 1, 1);

    QVERIFY(!seedCategorisedCertificate(db, QStringLiteral("s1"), m_vesselId,
                                        QStringLiteral("Safety Construction"),
                                        QStringLiteral("STATUTORY"), issued, safe)
                 .isEmpty());
    QVERIFY(!seedCategorisedCertificate(db, QStringLiteral("s2"), m_vesselId,
                                        QStringLiteral("Load Line"),
                                        QStringLiteral("STATUTORY"), issued, safe)
                 .isEmpty());
    // Expired a month ago: the one certificate needing attention, and it is
    // statutory.
    QVERIFY(!seedCategorisedCertificate(db, QStringLiteral("s3"), m_vesselId,
                                        QStringLiteral("Ballast Water Management"),
                                        QStringLiteral("STATUTORY"), issued,
                                        QDate(2026, 5, 1))
                 .isEmpty());

    QVERIFY(!seedCategorisedCertificate(db, QStringLiteral("c1"), m_vesselId,
                                        QStringLiteral("Class Hull"), QStringLiteral("CLASS"),
                                        issued, safe)
                 .isEmpty());
    QVERIFY(!seedCategorisedCertificate(db, QStringLiteral("c2"), m_vesselId,
                                        QStringLiteral("Class Machinery"),
                                        QStringLiteral("CLASS"), issued, safe)
                 .isEmpty());

    QVERIFY(!seedCategorisedCertificate(db, QStringLiteral("e1"), m_vesselId,
                                        QStringLiteral("Liferaft Servicing"),
                                        QStringLiteral("EQUIPMENT"), issued, safe)
                 .isEmpty());
}

void TestCertificateListRows::allReturnsEveryCategory()
{
    seedFleet();

    QSqlDatabase db = database();
    Source       source(db);

    QList<CertificateListRows::Row>           rows;
    QList<CertificateListRows::CategoryTally> tallies;
    QVERIFY2(source.rows.build(m_vesselId, onCategory(CertificateCategory::Unset), today(), &rows,
                               &tallies),
             qPrintable(source.rows.errorString()));

    QCOMPARE(rows.size(), 6);
}

void TestCertificateListRows::aCategoryReturnsOnlyThatCategory()
{
    seedFleet();

    QSqlDatabase db = database();
    Source       source(db);

    QList<CertificateListRows::Row>           rows;
    QList<CertificateListRows::CategoryTally> tallies;

    QVERIFY(source.rows.build(m_vesselId, onCategory(CertificateCategory::Class), today(), &rows,
                              &tallies));
    QCOMPARE(rows.size(), 2);
    for (const CertificateListRows::Row& row : rows) {
        QCOMPARE(row.certificate.category, CertificateCategory::Class);
    }

    QVERIFY(source.rows.build(m_vesselId, onCategory(CertificateCategory::Statutory), today(),
                              &rows, &tallies));
    QCOMPARE(rows.size(), 3);
    for (const CertificateListRows::Row& row : rows) {
        QCOMPARE(row.certificate.category, CertificateCategory::Statutory);
    }
}

void TestCertificateListRows::anEmptyCategoryReturnsNothingAndStillHasATab()
{
    seedFleet(); // nothing is seeded as OTHER

    QSqlDatabase db = database();
    Source       source(db);

    QList<CertificateListRows::Row>           rows;
    QList<CertificateListRows::CategoryTally> tallies;
    QVERIFY(source.rows.build(m_vesselId, onCategory(CertificateCategory::Other), today(), &rows,
                              &tallies));

    QVERIFY(rows.isEmpty());

    // The tab still exists and reads zero: one that vanished when its
    // category emptied would move the others under the cursor.
    QCOMPARE(tallies.size(), 5);
    QCOMPARE(tallyOf(tallies, CertificateCategory::Other).count, 0);
    QVERIFY(!tallyOf(tallies, CertificateCategory::Other).needsAttention);
}

void TestCertificateListRows::thereIsAlwaysOneTallyPerTabInDisplayOrder()
{
    seedFleet();

    QSqlDatabase db = database();
    Source       source(db);

    QList<CertificateListRows::Row>           rows;
    QList<CertificateListRows::CategoryTally> tallies;
    QVERIFY(source.rows.build(m_vesselId, onCategory(CertificateCategory::Unset), today(), &rows,
                              &tallies));

    // §3's order, which the widget relies on to put the numbers against the
    // tabs without matching on the category.
    const QList<CertificateCategory> expected{
        CertificateCategory::Unset, CertificateCategory::Statutory, CertificateCategory::Class,
        CertificateCategory::Equipment, CertificateCategory::Other};
    QCOMPARE(CertificateListRows::categoryOrder(), expected);
    QCOMPARE(tallies.size(), expected.size());
    for (int index = 0; index < expected.size(); ++index) {
        QCOMPARE(tallies.at(index).category, expected.at(index));
    }

    QCOMPARE(tallyOf(tallies, CertificateCategory::Unset).count, 6);
    QCOMPARE(tallyOf(tallies, CertificateCategory::Statutory).count, 3);
    QCOMPARE(tallyOf(tallies, CertificateCategory::Class).count, 2);
    QCOMPARE(tallyOf(tallies, CertificateCategory::Equipment).count, 1);
}

void TestCertificateListRows::countsAreTheSameWhicheverTabIsSelected()
{
    seedFleet();

    QSqlDatabase db = database();
    Source       source(db);

    QList<CertificateListRows::Row>           rows;
    QList<CertificateListRows::CategoryTally> onAll;
    QList<CertificateListRows::CategoryTally> onEquipment;

    QVERIFY(source.rows.build(m_vesselId, onCategory(CertificateCategory::Unset), today(), &rows,
                              &onAll));
    QVERIFY(source.rows.build(m_vesselId, onCategory(CertificateCategory::Equipment), today(),
                              &rows, &onEquipment));

    // Every tab shows its own number whichever tab is open. Standing on
    // Equipment must not make the other tabs read zero.
    for (CertificateCategory category : CertificateListRows::categoryOrder()) {
        QCOMPARE(tallyOf(onEquipment, category).count, tallyOf(onAll, category).count);
    }
    QCOMPARE(rows.size(), 1); // the Equipment build's own rows
}

void TestCertificateListRows::countsDoNotFollowTheFilters()
{
    seedFleet();

    QSqlDatabase db = database();
    Source       source(db);

    QList<CertificateListRows::Row>           rows;
    QList<CertificateListRows::CategoryTally> tallies;
    QVERIFY(source.rows.build(m_vesselId, onStatus(CertificateStatusFilter::NeedsAttention),
                              today(), &rows, &tallies));

    // **This is a deliberate change of behaviour.**
    // certificate-category-tabs-spec §3 had the counts follow the attention
    // checkbox — "with the checkbox ticked, Class (2) means two class
    // certificates needing attention" — which was reasonable when that
    // checkbox was the only filter on the screen.
    // certificate-updates-spec.md §2 replaces it with a Status drop-down, a
    // Document drop-down and a search box, and says the counts and marks
    // "do not change with search or filters". With a search box they
    // otherwise jump about on every keystroke, and a tab is a place to go
    // rather than a result; what the filters left is reported by "Showing 12
    // of 87" instead.
    QCOMPARE(rows.size(), 1); // the rows themselves still follow the filter
    QCOMPARE(tallyOf(tallies, CertificateCategory::Unset).count, 6);
    QCOMPARE(tallyOf(tallies, CertificateCategory::Statutory).count, 3);
    QCOMPARE(tallyOf(tallies, CertificateCategory::Class).count, 2);
    QCOMPARE(tallyOf(tallies, CertificateCategory::Equipment).count, 1);
}

void TestCertificateListRows::aCategoryWithAnExpiredCertificateNeedsAttention()
{
    seedFleet();

    QSqlDatabase db = database();
    Source       source(db);

    QList<CertificateListRows::Row>           rows;
    QList<CertificateListRows::CategoryTally> tallies;
    QVERIFY(source.rows.build(m_vesselId, onCategory(CertificateCategory::Unset), today(), &rows,
                              &tallies));

    QVERIFY(tallyOf(tallies, CertificateCategory::Statutory).needsAttention);

    // And All is marked too, because something on this vessel needs attention.
    QVERIFY(tallyOf(tallies, CertificateCategory::Unset).needsAttention);
}

void TestCertificateListRows::anAllValidCategoryDoesNotNeedAttention()
{
    seedFleet();

    QSqlDatabase db = database();
    Source       source(db);

    QList<CertificateListRows::Row>           rows;
    QList<CertificateListRows::CategoryTally> tallies;
    QVERIFY(source.rows.build(m_vesselId, onCategory(CertificateCategory::Unset), today(), &rows,
                              &tallies));

    // The whole value of the mark is that it is not on everything: Class
    // and Equipment hold only certificates valid for years yet.
    QVERIFY(!tallyOf(tallies, CertificateCategory::Class).needsAttention);
    QVERIFY(!tallyOf(tallies, CertificateCategory::Equipment).needsAttention);
    QVERIFY(!tallyOf(tallies, CertificateCategory::Other).needsAttention);
}

void TestCertificateListRows::marksFollowTheVesselNotTheFilters()
{
    seedFleet();

    QSqlDatabase db = database();
    Source       source(db);

    QList<CertificateListRows::Row>           rows;
    QList<CertificateListRows::CategoryTally> unfiltered;
    QList<CertificateListRows::CategoryTally> filtered;
    QList<CertificateListRows::CategoryTally> onClass;

    QVERIFY(source.rows.build(m_vesselId, onCategory(CertificateCategory::Unset), today(), &rows,
                              &unfiltered));
    QVERIFY(source.rows.build(m_vesselId, onStatus(CertificateStatusFilter::NeedsAttention),
                              today(), &rows, &filtered));

    // Standing on a tab that holds nothing needing attention, with the ⚠
    // filter on: the statutory tab must still be marked, which is the entire
    // point — a problem in a category nobody is looking at.
    CertificateListCriteria classAndAttention = onStatus(CertificateStatusFilter::NeedsAttention);
    classAndAttention.category                = CertificateCategory::Class;
    QVERIFY(source.rows.build(m_vesselId, classAndAttention, today(), &rows, &onClass));

    for (CertificateCategory category : CertificateListRows::categoryOrder()) {
        QCOMPARE(tallyOf(filtered, category).needsAttention,
                 tallyOf(unfiltered, category).needsAttention);
        QCOMPARE(tallyOf(onClass, category).needsAttention,
                 tallyOf(unfiltered, category).needsAttention);
    }
    QVERIFY(tallyOf(onClass, CertificateCategory::Statutory).needsAttention);
}

void TestCertificateListRows::aVesselThatCannotBeReadStillReturnsFiveTabs()
{
    // An empty vessel id, which the repository refuses. The tabs are filled
    // in before anything can fail, so the screen shows five zeros rather
    // than no tabs at all.
    QSqlDatabase db = database();
    Source       source(db);

    QList<CertificateListRows::Row>           rows;
    QList<CertificateListRows::CategoryTally> tallies;
    tallies.append(CertificateListRows::CategoryTally()); // junk, to be cleared

    source.rows.build(QString(), onCategory(CertificateCategory::Unset), today(), &rows,
                      &tallies);

    QCOMPARE(tallies.size(), 5);
    QVERIFY(rows.isEmpty());
}

void TestCertificateListRows::theStatusFilterKeepsOnlyWhatItNames()
{
    QSqlDatabase db = database();

    // One certificate per §2 table entry, each built so that exactly one
    // entry can claim it. today() is 1 June 2026 and the thresholds are the
    // seeded 30/60/90.
    const QDate issued = QDate(2022, 1, 1);

    // Expired three weeks ago.
    QVERIFY(!seedCategorisedCertificate(db, QStringLiteral("x1"), m_vesselId,
                                        QStringLiteral("Expired One"),
                                        QStringLiteral("STATUTORY"), issued, QDate(2026, 5, 10))
                 .isEmpty());
    // 20 days off: Critical, which "Expiring soon" also covers.
    QVERIFY(!seedCategorisedCertificate(db, QStringLiteral("x2"), m_vesselId,
                                        QStringLiteral("Critical One"),
                                        QStringLiteral("STATUTORY"), issued, QDate(2026, 6, 21))
                 .isEmpty());
    // No expiry at all.
    QVERIFY(!seedCategorisedCertificate(db, QStringLiteral("x3"), m_vesselId,
                                        QStringLiteral("Forever One"),
                                        QStringLiteral("STATUTORY"), issued, QDate())
                 .isEmpty());
    // Annual survey, issued 1 Jun 2023 and expiring 2027: the third
    // anniversary is 1 Jun 2026, so today is inside that window and nothing
    // satisfies it — Survey Overdue for the first and second anniversaries.
    QVERIFY(!seedCertificateWithSchedule(db, QStringLiteral("x4"), m_vesselId,
                                         QStringLiteral("Survey One"), QStringLiteral("4"),
                                         QDate(2023, 6, 1), QDate(2028, 6, 1),
                                         /*requiresAnnual=*/true)
                 .isEmpty());
    // Valid for years, nothing outstanding.
    QVERIFY(!seedCategorisedCertificate(db, QStringLiteral("x5"), m_vesselId,
                                        QStringLiteral("Quiet One"),
                                        QStringLiteral("STATUTORY"), issued, QDate(2031, 1, 1))
                 .isEmpty());

    Source source(db);

    QList<CertificateListRows::Row>           rows;
    QList<CertificateListRows::CategoryTally> tallies;

    QVERIFY(source.rows.build(m_vesselId, onStatus(CertificateStatusFilter::All), today(), &rows,
                              &tallies));
    QCOMPARE(rows.size(), 5);

    QVERIFY(source.rows.build(m_vesselId, onStatus(CertificateStatusFilter::Expired), today(),
                              &rows, &tallies));
    QCOMPARE(namesOf(rows), QStringList{QStringLiteral("Expired One")});

    QVERIFY(source.rows.build(m_vesselId, onStatus(CertificateStatusFilter::ExpiringSoon),
                              today(), &rows, &tallies));
    QCOMPARE(namesOf(rows), QStringList{QStringLiteral("Critical One")});

    QVERIFY(source.rows.build(m_vesselId, onStatus(CertificateStatusFilter::DoesNotExpire),
                              today(), &rows, &tallies));
    QCOMPARE(namesOf(rows), QStringList{QStringLiteral("Forever One")});

    QVERIFY(source.rows.build(m_vesselId, onStatus(CertificateStatusFilter::SurveyOverdue),
                              today(), &rows, &tallies));
    QCOMPARE(namesOf(rows), QStringList{QStringLiteral("Survey One")});

    // Nothing is in an open window or waiting for one to open in this set,
    // and nothing is under an extension: an entry that matches nothing must
    // come back empty rather than fall through to everything.
    QVERIFY(source.rows.build(m_vesselId, onStatus(CertificateStatusFilter::SurveyWindowOpen),
                              today(), &rows, &tallies));
    QVERIFY(rows.isEmpty());
    QVERIFY(source.rows.build(m_vesselId, onStatus(CertificateStatusFilter::ShortTermExtension),
                              today(), &rows, &tallies));
    QVERIFY(rows.isEmpty());
}

void TestCertificateListRows::theDocumentFilterSplitsTheList()
{
    seedFleet();

    QSqlDatabase db = database();
    QVERIFY(!seedAttachment(db, QStringLiteral("a1"), QStringLiteral("s1"),
                            QStringLiteral("v1/doc.pdf"),
                            QDateTime(QDate(2026, 5, 20), QTime(9, 0), QTimeZone::UTC))
                 .isEmpty());

    Source source(db);

    QList<CertificateListRows::Row>           rows;
    QList<CertificateListRows::CategoryTally> tallies;

    CertificateListCriteria withDocument;
    withDocument.document = CertificateDocumentFilter::WithDocument;
    QVERIFY(source.rows.build(m_vesselId, withDocument, today(), &rows, &tallies));
    QCOMPARE(namesOf(rows), QStringList{QStringLiteral("Safety Construction")});

    CertificateListCriteria withoutDocument;
    withoutDocument.document = CertificateDocumentFilter::WithoutDocument;
    QVERIFY(source.rows.build(m_vesselId, withoutDocument, today(), &rows, &tallies));
    QCOMPARE(rows.size(), 5);

    // And the tallies are untouched by it, like every other filter (§2).
    QCOMPARE(tallyOf(tallies, CertificateCategory::Unset).count, 6);
}

void TestCertificateListRows::aRowCarriesWhenItsDocumentWasAttached()
{
    seedFleet();

    QSqlDatabase    db       = database();
    const QDateTime attached = QDateTime(QDate(2026, 5, 20), QTime(9, 0), QTimeZone::UTC);
    QVERIFY(!seedAttachment(db, QStringLiteral("a1"), QStringLiteral("s1"),
                            QStringLiteral("v1/doc.pdf"), attached)
                 .isEmpty());

    Source source(db);

    QList<CertificateListRows::Row>           rows;
    QList<CertificateListRows::CategoryTally> tallies;
    QVERIFY(source.rows.build(m_vesselId, onCategory(CertificateCategory::Unset), today(), &rows,
                              &tallies));

    // §5: read for the whole vessel in one query and carried on the row, so
    // the paperclip, its tooltip and the Attached column are one fact rather
    // than three lookups.
    int checked = 0;
    for (const CertificateListRows::Row& row : rows) {
        if (row.certificate.id == QStringLiteral("s1")) {
            QVERIFY(row.hasDocument);
            QCOMPARE(row.attachedAt, attached);
            ++checked;
        } else {
            QVERIFY(!row.hasDocument);
            QVERIFY(!row.attachedAt.isValid());
        }
    }
    QCOMPARE(checked, 1);
}

void TestCertificateListRows::theSearchNarrowsTheList()
{
    QSqlDatabase db = database();

    QVERIFY(!seedSearchableCertificate(
                 db, QStringLiteral("f1"), m_vesselId, QStringLiteral("15D"),
                 QStringLiteral("Oil Pollution Prevention"), QStringLiteral("IOPP-2025-77"),
                 QStringLiteral("Lloyd's Register"), QStringLiteral("Limassol"),
                 QStringLiteral("Main engine"), QStringLiteral("Renewed after dry dock"))
                 .isEmpty());
    QVERIFY(!seedSearchableCertificate(db, QStringLiteral("f2"), m_vesselId,
                                       QStringLiteral("16"), QStringLiteral("Load Line"),
                                       QStringLiteral("LL-9001"), QStringLiteral("DNV"),
                                       QStringLiteral("Piraeus"), QStringLiteral("Hull"),
                                       QStringLiteral("Nothing outstanding"))
                 .isEmpty());

    Source source(db);

    QList<CertificateListRows::Row>           rows;
    QList<CertificateListRows::CategoryTally> tallies;

    // A plain lambda, not one with QVERIFY2 inside it: those expand to a
    // `return` and so cannot live in anything that returns a value.
    const auto searchFor = [&](const QString& text) {
        CertificateListCriteria criteria;
        criteria.searchText = text;
        if (!source.rows.build(m_vesselId, criteria, today(), &rows, &tallies)) {
            return QStringList{source.rows.errorString()};
        }
        return namesOf(rows);
    };


    // A field that is a column, and one that is not: §1 searches seven
    // fields, three of which are not on screen.
    QCOMPARE(searchFor(QStringLiteral("load")), QStringList{QStringLiteral("Load Line")});
    QCOMPARE(searchFor(QStringLiteral("dnv")), QStringList{QStringLiteral("Load Line")});
    QCOMPARE(searchFor(QStringLiteral("piraeus")), QStringList{QStringLiteral("Load Line")});
    QCOMPARE(searchFor(QStringLiteral("main engine")),
             QStringList{QStringLiteral("Oil Pollution Prevention")});
    QCOMPARE(searchFor(QStringLiteral("dry dock")),
             QStringList{QStringLiteral("Oil Pollution Prevention")});
    QCOMPARE(searchFor(QStringLiteral("15D")),
             QStringList{QStringLiteral("Oil Pollution Prevention")});

    // §1: several words narrow, and need not be in the same field — here one
    // is in the certificate number and the other in the notes.
    QCOMPARE(searchFor(QStringLiteral("IOPP dock")),
             QStringList{QStringLiteral("Oil Pollution Prevention")});

    // Nothing matches: an empty list, not everything.
    QVERIFY(searchFor(QStringLiteral("zzz")).isEmpty());

    // An empty box is not a filter.
    QCOMPARE(searchFor(QString()).size(), 2);
}

void TestCertificateListRows::theSearchCombinesWithTheCategoryAndTheStatus()
{
    seedFleet();

    QSqlDatabase db = database();
    Source       source(db);

    QList<CertificateListRows::Row>           rows;
    QList<CertificateListRows::CategoryTally> tallies;

    // "Class" matches both class certificates by name; the Equipment tab
    // then leaves none of them.
    CertificateListCriteria classTab;
    classTab.category   = CertificateCategory::Class;
    classTab.searchText = QStringLiteral("class");
    QVERIFY(source.rows.build(m_vesselId, classTab, today(), &rows, &tallies));
    QCOMPARE(rows.size(), 2);

    CertificateListCriteria equipmentTab = classTab;
    equipmentTab.category                = CertificateCategory::Equipment;
    QVERIFY(source.rows.build(m_vesselId, equipmentTab, today(), &rows, &tallies));
    QVERIFY(rows.isEmpty());

    // And with Status: "Ballast" is the one expired certificate, so it
    // survives ⚠ and "Load" does not.
    CertificateListCriteria attentionAndSearch =
        onStatus(CertificateStatusFilter::NeedsAttention);
    attentionAndSearch.searchText = QStringLiteral("ballast");
    QVERIFY(source.rows.build(m_vesselId, attentionAndSearch, today(), &rows, &tallies));
    QCOMPARE(namesOf(rows), QStringList{QStringLiteral("Ballast Water Management")});

    attentionAndSearch.searchText = QStringLiteral("load");
    QVERIFY(source.rows.build(m_vesselId, attentionAndSearch, today(), &rows, &tallies));
    QVERIFY(rows.isEmpty());
}

// QTEST_MAIN, not QTEST_APPLESS_MAIN: there are no widgets here, but opening
// a SQLite connection needs an application object — without one this crashes
// before the first test runs, which is how it was found. The pure-domain
// suites next door can be APPLESS because they touch no database.
QTEST_MAIN(TestCertificateListRows)
#include "tst_CertificateListRows.moc"
