#include "DocumentHistoryTestSupport.h"

#include "app/AttentionCounts.h"
#include "app/AttentionLine.h"
#include "app/IModule.h"
#include "modules/documents/DocumentReviewAlertProvider.h"
#include "modules/documents/data/DocumentControlWrites.h"
#include "modules/documents/data/DocumentRegisterReader.h"
#include "modules/documents/domain/DocumentControl.h"
#include "modules/documents/ui/DocumentRegisterModel.h"
#include "modules/documents/ui/DocumentRegisterView.h"

#include <QComboBox>
#include <QDate>
#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>
#include <QTableView>
#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;

namespace {

// A module whose only job is to carry one provider into
// AttentionCounts::sweep(). The sweep asks a module for its providers and its
// display name and nothing else, so this is the whole of it.
class FakeModule : public IModule
{
public:
    FakeModule(QString id, QString name, QList<AlertProvider*> providers)
        : m_id(std::move(id))
        , m_name(std::move(name))
        , m_providers(std::move(providers))
    {
    }

    QString  id() const override { return m_id; }
    QString  displayName() const override { return m_name; }
    QIcon    icon() const override { return QIcon(); }
    QWidget* createMainWidget(QWidget*) override { return nullptr; }
    QList<Migration>      migrations() const override { return {}; }
    QList<AlertProvider*> alertProviders() override { return m_providers; }

private:
    QString               m_id;
    QString               m_name;
    QList<AlertProvider*> m_providers;
};

// A certificates-shaped provider: one vessel, a count, and its own words for
// it. The real one needs a fleet of certificates to say anything, and what is
// being tested here is the wording of the line.
class FakeCertificates : public AlertProvider
{
public:
    FakeCertificates(QString vesselId, QString vesselName, int count)
        : m_vesselId(std::move(vesselId))
        , m_vesselName(std::move(vesselName))
        , m_count(count)
    {
    }

    QList<VesselAttentionCount> attentionByVessel() const override
    {
        return {{m_vesselId, m_vesselName, m_count}};
    }

    QString itemNoun(int count) const override
    {
        return count == 1 ? QStringLiteral("1 certificate")
                          : QStringLiteral("%1 certificates").arg(count);
    }

private:
    QString m_vesselId;
    QString m_vesselName;
    int     m_count = 0;
};

} // namespace

// **The attention line counts documents as "certificates"**
// (step4-followups-spec.md §6).
//
// What the developer saw: the line read "⚠ 93 certificates need attention"
// however many of those 93 were document reviews — it was written when
// certificates were the only module, so step 4's review alert was counted
// under somebody else's word and so "could not be seen".
//
// The bug itself is kept under test rather than only described: handed no
// words, the line still produces exactly what it produced before §6 —
// "⚠ 94 certificates need attention · 1 vessel" for 93 certificates and one
// document review — and the first case below asserts both that sentence and
// the one that replaces it.
class TestDocumentAttentionLine : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void aCompanyReviewDueSoonIsCounted();
    void theLineNamesEachModulesCountInItsOwnWords();
    void theCompanyLibraryIsNotCountedAsAVessel();
    void thePanelListsTheCompanyLibraryAsItsOwnRow();
    void viewOpensTheRegisterFilteredToReviewDue();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    // A File document published, with a review interval, so its review date
    // is `effective` plus `intervalMonths`.
    QString dueDocument(Stack& s, const QString& vesselId, const QString& name,
                        const QDate& effective, int intervalMonths);

    QString m_connectionName;
};

void TestDocumentAttentionLine::init()
{
    m_connectionName = QStringLiteral("attline_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
}

void TestDocumentAttentionLine::cleanup()
{
    closeDatabase(m_connectionName);
}

QString TestDocumentAttentionLine::dueDocument(Stack& s, const QString& vesselId,
                                               const QString& name, const QDate& effective,
                                               int intervalMonths)
{
    QString documentId;
    if (!addDocumentIn(s, vesselId, QString(), name, SpaceKind::File, &documentId)) {
        return QString();
    }
    if (!s.filePublisher.upload(documentId, QStringLiteral("plan.pdf"),
                                QByteArrayLiteral("%PDF-1.4"),
                                QStringLiteral("application/pdf"), QString(), QString())) {
        return QString();
    }

    DocumentRevisionControl control = anyControl(s);
    control.effectiveDate           = effective;
    if (!s.filePublisher.publish(documentId, QStringLiteral("First issue"), control)) {
        return QString();
    }

    DocumentControlWrites::Properties properties;
    properties.reviewIntervalMonths = intervalMonths;
    if (!s.controlWrites.saveProperties(documentId, properties)) {
        return QString();
    }
    return documentId;
}

void TestDocumentAttentionLine::aCompanyReviewDueSoonIsCounted()
{
    // §6's test case: "a company document with a review due within 30 days
    // and none overdue". Twelve months after a date ten days short of a year
    // ago, so the review falls ten days from today.
    Stack s(database(), officeContext());
    QVERIFY(!dueDocument(s, QString(), QStringLiteral("Company Plan"),
                         QDate::currentDate().addYears(-1).addDays(10), 12)
                 .isEmpty());

    DocumentReviewAlertProvider provider(s.scope, s.registerReader, officeContext());
    const QList<VesselAttentionCount> counts = provider.attentionByVessel();

    QCOMPARE(counts.size(), 1);
    QCOMPARE(counts.first().count, 1);
    QVERIFY2(counts.first().vesselId.isEmpty(), "the Company library belongs to no vessel");

    // The module's own words, singular and plural, which is what §6 adds to
    // AlertProvider.
    QCOMPARE(provider.itemNoun(1), QStringLiteral("1 document review"));
    QCOMPARE(provider.itemNoun(2), QStringLiteral("2 document reviews"));
}

void TestDocumentAttentionLine::theLineNamesEachModulesCountInItsOwnWords()
{
    Stack s(database(), officeContext());
    const QString vesselId = seedVessel(*&s.db, QStringLiteral("v1"),
                                        QStringLiteral("V UNO"), QStringLiteral("9074729"));
    QVERIFY(!vesselId.isEmpty());

    QVERIFY(!dueDocument(s, QString(), QStringLiteral("Company Plan"),
                         QDate::currentDate().addYears(-1).addDays(10), 12)
                 .isEmpty());

    DocumentReviewAlertProvider reviews(s.scope, s.registerReader, officeContext());
    FakeCertificates            certificates(vesselId, QStringLiteral("V UNO"), 93);

    FakeModule certificatesModule(QStringLiteral("certificates"),
                                  QStringLiteral("Certificates"), {&certificates});
    FakeModule documentsModule(QStringLiteral("documents"), QStringLiteral("Documents"),
                               {&reviews});

    const AttentionCounts::Totals totals =
        AttentionCounts::sweep({&certificatesModule, &documentsModule});

    // One phrase per provider, in the order the modules were swept.
    QCOMPARE(totals.phrases,
             QStringList({QStringLiteral("93 certificates"),
                          QStringLiteral("1 document review")}));

    AttentionLine line;
    line.setEntries(totals.entries, totals.phrases);

    // §6, word for word: each module's count in that module's own words.
    QCOMPARE(line.summary(),
             QStringLiteral("⚠ 93 certificates · 1 document review need attention · 1 vessel"));

    // **The bug, kept under test.** With no words to go by, the line falls
    // back to what it said before §6: the whole count as certificates, the
    // document review included — which is why the developer "did not see"
    // step 4's review alert.
    AttentionLine asItWas;
    asItWas.setEntries(totals.entries);
    QCOMPARE(asItWas.summary(),
             QStringLiteral("⚠ 94 certificates need attention · 1 vessel"));
}

void TestDocumentAttentionLine::theCompanyLibraryIsNotCountedAsAVessel()
{
    // §6: "'· N vessels' counts vessels only; the Company library is not a
    // vessel." A company review on its own therefore leaves the vessel half
    // off altogether rather than claiming one.
    Stack s(database(), officeContext());
    QVERIFY(!dueDocument(s, QString(), QStringLiteral("Company Plan"),
                         QDate::currentDate().addYears(-1).addDays(10), 12)
                 .isEmpty());

    DocumentReviewAlertProvider reviews(s.scope, s.registerReader, officeContext());
    FakeModule                  documentsModule(QStringLiteral("documents"),
                                                QStringLiteral("Documents"), {&reviews});

    const AttentionCounts::Totals totals = AttentionCounts::sweep({&documentsModule});

    AttentionLine line;
    line.setEntries(totals.entries, totals.phrases);
    QCOMPARE(line.summary(), QStringLiteral("⚠ 1 document review need attention"));
}

void TestDocumentAttentionLine::thePanelListsTheCompanyLibraryAsItsOwnRow()
{
    // §6: "the panel opened from the line lists the Company library as its
    // own row … with a View button."
    Stack s(database(), officeContext());
    QVERIFY(!dueDocument(s, QString(), QStringLiteral("Company Plan"),
                         QDate::currentDate().addYears(-1).addDays(10), 12)
                 .isEmpty());

    DocumentReviewAlertProvider reviews(s.scope, s.registerReader, officeContext());
    FakeModule                  documentsModule(QStringLiteral("documents"),
                                                QStringLiteral("Documents"), {&reviews});
    const AttentionCounts::Totals totals = AttentionCounts::sweep({&documentsModule});

    AttentionLine line;
    line.setEntries(totals.entries, totals.phrases);

    QStringList shown;
    for (QLabel* label : line.findChildren<QLabel*>()) {
        shown << label->text();
    }
    QVERIFY2(shown.contains(QStringLiteral("Company library")), qPrintable(shown.join(u'|')));
    QVERIFY2(shown.contains(QStringLiteral("1 document review")),
             qPrintable(shown.join(u'|')));

    // And View asks for the documents module and the Company library, which
    // is the empty vessel id this module uses everywhere.
    // Caught in a lambda rather than with QSignalSpy, which cannot store an
    // IModule* without the type being registered with the meta-object
    // system — and registering an interface for the sake of one assertion
    // would be a change to app/ that nothing else wants.
    int      presses = 0;
    IModule* asked   = nullptr;
    QString  askedFor;
    connect(&line, &AttentionLine::viewRequested, &line,
            [&](IModule* module, const QString& vesselId) {
                ++presses;
                asked    = module;
                askedFor = vesselId;
            });

    QList<QPushButton*> views =
        line.findChildren<QPushButton*>(QStringLiteral("alertBannerView"));
    QCOMPARE(views.size(), 1);
    views.first()->click();

    QCOMPARE(presses, 1);
    QCOMPARE(asked, static_cast<IModule*>(&documentsModule));
    QVERIFY2(askedFor.isEmpty(), "the Company library, which belongs to no vessel");
}

void TestDocumentAttentionLine::viewOpensTheRegisterFilteredToReviewDue()
{
    // §6: "a View button that opens Documents → Register filtered to
    // 'Review due'." What the shell does with the press is to open the
    // register and narrow it; this is the narrowing, on the register itself.
    Stack s(database(), officeContext());
    QVERIFY(!dueDocument(s, QString(), QStringLiteral("Company Plan"),
                         QDate::currentDate().addYears(-1).addDays(10), 12)
                 .isEmpty());
    QVERIFY(!dueDocument(s, QString(), QStringLiteral("Settled Plan"),
                         QDate::currentDate().addDays(-10), 12)
                 .isEmpty());

    QList<DocumentRegisterReader::Row> rows;
    QVERIFY(s.registerReader.rows(QString(), /*includeArchived=*/false,
                                  QDate::currentDate(), &rows));
    QCOMPARE(rows.size(), 2);

    DocumentRegisterView view;
    view.model()->setRows(rows);
    view.refresh(QStringLiteral("Company library"));

    // Both documents to begin with: the register is the whole library.
    QCOMPARE(view.shownModel()->rowCount(), 2);

    view.showReviewsDue();

    // Only the one that is due, and the filter row says so, so the reader
    // can widen it again.
    QCOMPARE(view.shownModel()->rowCount(), 1);
    auto* review = view.findChild<QComboBox*>(QStringLiteral("registerReviewFilter"));
    QVERIFY(review != nullptr);
    QCOMPARE(review->currentText(), QStringLiteral("Review due or overdue"));
}

QTEST_MAIN(TestDocumentAttentionLine)
#include "tst_DocumentAttentionLine.moc"
