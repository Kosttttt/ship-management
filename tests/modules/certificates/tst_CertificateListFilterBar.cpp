#include "CertificateTestSupport.h"

#include "core/AppSettingRepository.h"
#include "core/HouseDate.h"
#include "modules/certificates/data/CertificateExtensionRepository.h"
#include "modules/certificates/data/CertificateRepository.h"
#include "modules/certificates/data/EndorsementRepository.h"
#include "modules/certificates/service/CertificateListCriteria.h"
#include "modules/certificates/ui/CertificateListFilterBar.h"
#include "modules/certificates/ui/CertificateListWidget.h"
#include "modules/certificates/ui/CertificateRowRenderer.h"

#include <QComboBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QStackedWidget>
#include <QTableWidget>
#include <QToolButton>
#include <QtTest>

using namespace CertificateTestSupport;

// **The row of controls above the list** (certificate-updates-spec.md §1 and
// §2), as it behaves on the screen: the search box and its two keys, the two
// drop-downs, "Showing x of y", the empty state and its "Clear filters" link,
// the sort drop-down and the table header agreeing with each other, and the
// Attached column.
//
// What each filter *means* is tested a layer down in
// tst_CertificateListRows — the service decides which rows survive. This
// suite is about the screen: that the controls exist, that turning one moves
// the table, and that the screen says how many rows are left.
class TestCertificateListFilterBar : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void typingInTheSearchBoxNarrowsTheTable();
    void escapeClearsTheSearch();
    void controlFPutsTheCursorInTheSearchBox();

    void theCountLineSaysHowManyOfHowMany();
    void anEmptyResultShowsTheClearFiltersLinkInstead();
    void clearFiltersBringsEverythingBack();

    void theViewButtonClearsTheSearchAndTheDocumentFilter();

    void theSortDropDownAndTheHeaderFollowEachOther();
    void blankDatesStayAtTheBottomBothWays();
    void blankDaysLeftStayAtTheBottomBothWays();

    void theAttachedColumnShowsTheDateTheDocumentArrived();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    static QLineEdit* searchOf(CertificateListWidget& widget)
    {
        return widget.findChild<QLineEdit*>(QStringLiteral("certificateSearchBox"));
    }
    static QComboBox* statusOf(CertificateListWidget& widget)
    {
        return widget.findChild<QComboBox*>(QStringLiteral("statusFilterCombo"));
    }
    static QComboBox* documentOf(CertificateListWidget& widget)
    {
        return widget.findChild<QComboBox*>(QStringLiteral("documentFilterCombo"));
    }
    static QComboBox* sortOf(CertificateListWidget& widget)
    {
        return widget.findChild<QComboBox*>(QStringLiteral("sortByCombo"));
    }
    static QToolButton* directionOf(CertificateListWidget& widget)
    {
        return widget.findChild<QToolButton*>(QStringLiteral("sortDirectionButton"));
    }
    static QTableWidget* tableOf(CertificateListWidget& widget)
    {
        return widget.findChild<QTableWidget*>(QStringLiteral("certificateTable"));
    }
    static QLabel* countsOf(CertificateListWidget& widget)
    {
        return widget.findChild<QLabel*>(QStringLiteral("showingCountLabel"));
    }
    static QStackedWidget* tableStackOf(CertificateListWidget& widget)
    {
        return widget.findChild<QStackedWidget*>(QStringLiteral("certificateTableStack"));
    }
    static QLabel* emptyStateOf(CertificateListWidget& widget)
    {
        return widget.findChild<QLabel*>(QStringLiteral("noMatchesLabel"));
    }

    // The search box waits 150 ms before it reloads, so that a reload does
    // not run on every keystroke. Tests have to wait it out.
    static void settleSearch() { QTest::qWait(250); }

    static void choose(QComboBox* combo, int value)
    {
        QVERIFY(combo != nullptr);
        const int index = combo->findData(value);
        QVERIFY(index >= 0);
        combo->setCurrentIndex(index);
    }

    static QString cell(CertificateListWidget& widget, int row, CertificateColumn column)
    {
        QTableWidgetItem* item = tableOf(widget)->item(row, static_cast<int>(column));
        return item == nullptr ? QString() : item->text();
    }

    void seedThree();

    QString m_connectionName;
    QString m_vesselId;
};

void TestCertificateListFilterBar::init()
{
    m_connectionName = QStringLiteral("filterbar_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));

    QSqlDatabase db = database();
    m_vesselId      = seedVessel(db, QStringLiteral("v1"), QStringLiteral("MV Alpha"),
                                 QStringLiteral("9074729"));
    QVERIFY(!m_vesselId.isEmpty());
}

void TestCertificateListFilterBar::cleanup()
{
    closeDatabase(m_connectionName);
}

void TestCertificateListFilterBar::seedThree()
{
    QSqlDatabase db = database();

    // One with a certificate number nobody can see in a column, which is the
    // point of §1 searching seven fields.
    QVERIFY(!seedSearchableCertificate(db, QStringLiteral("c1"), m_vesselId,
                                       QStringLiteral("1"), QStringLiteral("Load Line"),
                                       QStringLiteral("LL-4471"), QStringLiteral("DNV"),
                                       QStringLiteral("Piraeus"), QString(), QString())
                 .isEmpty());
    QVERIFY(!seedSearchableCertificate(db, QStringLiteral("c2"), m_vesselId,
                                       QStringLiteral("2"), QStringLiteral("Safety Radio"),
                                       QStringLiteral("SR-9000"), QStringLiteral("Lloyd's"),
                                       QStringLiteral("Limassol"), QString(), QString())
                 .isEmpty());
    QVERIFY(!seedSearchableCertificate(db, QStringLiteral("c3"), m_vesselId,
                                       QStringLiteral("3"), QStringLiteral("Safety Equipment"),
                                       QStringLiteral("SE-1200"), QStringLiteral("Lloyd's"),
                                       QStringLiteral("Limassol"), QString(), QString())
                 .isEmpty());
}

// Everything the widget needs, so each test is four lines rather than twelve.
// It deliberately declares no `db` of its own: several tests seed rows before
// building the widget and already have one.
#define BUILD_WIDGET()                                                                       \
    QSqlDatabase                   widgetDb = database();                                    \
    const InstallationContext      context  = officeContext();                               \
    CertificateRepository          certificates(widgetDb, context);                          \
    EndorsementRepository          endorsements(widgetDb, context);                          \
    CertificateExtensionRepository extensions(widgetDb, context);                            \
    AppSettingRepository           appSettings(widgetDb);                                    \
    AttachmentFixture              attachments(widgetDb, context);                           \
    CertificateListWidget          widget(certificates, endorsements, extensions,              \
                                 attachments.service, attachments.repository, appSettings,     \
                                 attachments.csvExporter, attachments.csvImporter,             \
                                 attachments.reportBuilder, context);                          \
    widget.setVesselId(m_vesselId)


void TestCertificateListFilterBar::typingInTheSearchBoxNarrowsTheTable()
{
    seedThree();
    BUILD_WIDGET();

    QCOMPARE(tableOf(widget)->rowCount(), 3);

    QLineEdit* search = searchOf(widget);
    QVERIFY(search != nullptr);

    // Part of a name.
    search->setText(QStringLiteral("safety"));
    settleSearch();
    QCOMPARE(tableOf(widget)->rowCount(), 2);

    // A certificate number, which is not one of the columns on screen.
    search->setText(QStringLiteral("LL-4471"));
    settleSearch();
    QCOMPARE(tableOf(widget)->rowCount(), 1);
    QCOMPARE(cell(widget, 0, CertificateColumn::Name), QStringLiteral("Load Line"));

    // Emptying it brings everything back.
    search->clear();
    settleSearch();
    QCOMPARE(tableOf(widget)->rowCount(), 3);
}

void TestCertificateListFilterBar::escapeClearsTheSearch()
{
    seedThree();
    BUILD_WIDGET();

    QLineEdit* search = searchOf(widget);
    search->setText(QStringLiteral("safety"));
    settleSearch();
    QCOMPARE(tableOf(widget)->rowCount(), 2);

    // §1: Esc in the box clears it. Not a shortcut — a key the box itself
    // handles, so it cannot clear the search from anywhere else on the screen.
    QTest::keyClick(search, Qt::Key_Escape);
    settleSearch();
    QVERIFY(search->text().isEmpty());
    QCOMPARE(tableOf(widget)->rowCount(), 3);
}

void TestCertificateListFilterBar::controlFPutsTheCursorInTheSearchBox()
{
    seedThree();
    BUILD_WIDGET();

    widget.show();
    QVERIFY(QTest::qWaitForWindowExposed(&widget));
    widget.activateWindow();

    // The shortcut is scoped to this screen and its children, so the key only
    // reaches it while something on the screen has the focus — which is
    // exactly the point: Ctrl+F in another module must not jump here.
    tableOf(widget)->setFocus();
    QTRY_VERIFY(tableOf(widget)->hasFocus());

    QLineEdit* search = searchOf(widget);
    QVERIFY(!search->hasFocus());

    QTest::keyClick(tableOf(widget), Qt::Key_F, Qt::ControlModifier);
    QTRY_VERIFY(search->hasFocus());
}

void TestCertificateListFilterBar::theCountLineSaysHowManyOfHowMany()
{
    seedThree();
    BUILD_WIDGET();

    QLabel* counts = countsOf(widget);
    QVERIFY(counts != nullptr);
    // §2: the line appears "whenever any filter or search is active", so an
    // unfiltered list says nothing — a vessel's own total is what the tab
    // already shows, and "Showing 87 of 87" is noise.
    QVERIFY(counts->text().isEmpty());

    searchOf(widget)->setText(QStringLiteral("safety"));
    settleSearch();
    // §2: "of 3" is the whole tab, not the filtered number — that is what
    // makes the line worth reading.
    QCOMPARE(counts->text(), QStringLiteral("Showing 2 of 3"));

    // And clearing the search takes it away again.
    searchOf(widget)->clear();
    settleSearch();
    QVERIFY(counts->text().isEmpty());

}

void TestCertificateListFilterBar::anEmptyResultShowsTheClearFiltersLinkInstead()
{
    seedThree();
    BUILD_WIDGET();

    QStackedWidget* stack = tableStackOf(widget);
    QVERIFY(stack != nullptr);
    QCOMPARE(stack->currentIndex(), 0); // the table

    searchOf(widget)->setText(QStringLiteral("nothing matches this"));
    settleSearch();

    // §2: an empty table looks like "this vessel has no certificates", which
    // is a different and much more worrying fact.
    QCOMPARE(stack->currentIndex(), 1);
    QLabel* empty = emptyStateOf(widget);
    QVERIFY(empty != nullptr);
    QVERIFY2(empty->text().contains(QStringLiteral("Clear filters")), qPrintable(empty->text()));
    QCOMPARE(countsOf(widget)->text(), QStringLiteral("Showing 0 of 3"));
}

void TestCertificateListFilterBar::clearFiltersBringsEverythingBack()
{
    seedThree();
    BUILD_WIDGET();

    searchOf(widget)->setText(QStringLiteral("safety"));
    choose(documentOf(widget), static_cast<int>(CertificateDocumentFilter::WithDocument));
    choose(statusOf(widget), static_cast<int>(CertificateStatusFilter::Expired));
    settleSearch();
    QCOMPARE(tableOf(widget)->rowCount(), 0);

    // The link in the empty state does what the filter bar's own
    // clearFilters() does, which is the same thing the test can call.
    auto* bar = widget.findChild<CertificateListFilterBar*>();
    QVERIFY(bar != nullptr);
    bar->clearFilters();
    settleSearch();

    QVERIFY(searchOf(widget)->text().isEmpty());
    QCOMPARE(statusOf(widget)->currentData().toInt(),
             static_cast<int>(CertificateStatusFilter::All));
    QCOMPARE(documentOf(widget)->currentData().toInt(),
             static_cast<int>(CertificateDocumentFilter::All));
    QCOMPARE(tableOf(widget)->rowCount(), 3);
    QCOMPARE(tableStackOf(widget)->currentIndex(), 0);
}

void TestCertificateListFilterBar::theViewButtonClearsTheSearchAndTheDocumentFilter()
{
    QSqlDatabase db = database();
    // One expired certificate, so ⚠ has something to find.
    const QDate today = QDate::currentDate();
    QVERIFY(!seedCertificateWithSchedule(db, QStringLiteral("x1"), m_vesselId,
                                         QStringLiteral("Lapsed"), QStringLiteral("0"),
                                         today.addYears(-5), today.addDays(-2), false)
                 .isEmpty());
    seedThree();

    BUILD_WIDGET();

    // Somebody has been searching and filtering by document when the alert
    // banner's View button is pressed.
    searchOf(widget)->setText(QStringLiteral("safety"));
    choose(documentOf(widget), static_cast<int>(CertificateDocumentFilter::WithDocument));
    settleSearch();

    widget.setNeedsAttentionFilter(true);
    settleSearch();

    // §2: View clears the search and puts Document back to All, because
    // otherwise it lands on an empty table and the alert looks wrong.
    QVERIFY(searchOf(widget)->text().isEmpty());
    QCOMPARE(documentOf(widget)->currentData().toInt(),
             static_cast<int>(CertificateDocumentFilter::All));
    QCOMPARE(statusOf(widget)->currentData().toInt(),
             static_cast<int>(CertificateStatusFilter::NeedsAttention));
    QCOMPARE(tableOf(widget)->rowCount(), 1);
    QCOMPARE(cell(widget, 0, CertificateColumn::Name), QStringLiteral("Lapsed"));
}

void TestCertificateListFilterBar::theSortDropDownAndTheHeaderFollowEachOther()
{
    seedThree();
    BUILD_WIDGET();

    QComboBox*   sort  = sortOf(widget);
    QToolButton* arrow = directionOf(widget);
    QVERIFY(sort != nullptr);
    QVERIFY(arrow != nullptr);

    // Picking a column in the drop-down sorts the table by it.
    choose(sort, static_cast<int>(CertificateColumn::Name));
    QCOMPARE(tableOf(widget)->horizontalHeader()->sortIndicatorSection(),
             static_cast<int>(CertificateColumn::Name));
    QCOMPARE(cell(widget, 0, CertificateColumn::Name), QStringLiteral("Load Line"));

    // The arrow turns it round.
    arrow->click();
    QCOMPARE(tableOf(widget)->horizontalHeader()->sortIndicatorOrder(), Qt::DescendingOrder);
    QCOMPARE(cell(widget, 0, CertificateColumn::Name), QStringLiteral("Safety Radio"));

    // And a click on the header itself moves the drop-down, so the two never
    // disagree about what the table is sorted by (§2).
    tableOf(widget)->sortByColumn(static_cast<int>(CertificateColumn::ListNumber),
                                 Qt::AscendingOrder);
    QCOMPARE(sort->currentData().toInt(), static_cast<int>(CertificateColumn::ListNumber));
    QVERIFY(!arrow->isChecked());
}

void TestCertificateListFilterBar::blankDatesStayAtTheBottomBothWays()
{
    QSqlDatabase db = database();
    // Two with expiry dates and one that never expires.
    QVERIFY(!seedCategorisedCertificate(db, QStringLiteral("c1"), m_vesselId,
                                        QStringLiteral("Later"), QStringLiteral("STATUTORY"),
                                        QDate(2026, 1, 1), QDate(2030, 1, 1))
                 .isEmpty());
    QVERIFY(!seedCategorisedCertificate(db, QStringLiteral("c2"), m_vesselId,
                                        QStringLiteral("Sooner"), QStringLiteral("STATUTORY"),
                                        QDate(2026, 1, 1), QDate(2028, 1, 1))
                 .isEmpty());
    QVERIFY(!seedCategorisedCertificate(db, QStringLiteral("c3"), m_vesselId,
                                        QStringLiteral("Never"), QStringLiteral("STATUTORY"),
                                        QDate(2026, 1, 1), QDate())
                 .isEmpty());

    BUILD_WIDGET();

    const int expiry = static_cast<int>(CertificateColumn::Expiry);

    // §11 item 3. The blank means "does not expire", which is neither the
    // earliest date nor the latest, so it belongs out of the way in both
    // directions — before this round, reversing the column brought a
    // screenful of blanks to the top.
    tableOf(widget)->sortByColumn(expiry, Qt::AscendingOrder);
    QCOMPARE(cell(widget, 0, CertificateColumn::Name), QStringLiteral("Sooner"));
    QCOMPARE(cell(widget, 2, CertificateColumn::Name), QStringLiteral("Never"));
    // The cell says so in words rather than being blank, but it has no date
    // in it, which is what puts it at the bottom.
    QCOMPARE(cell(widget, 2, CertificateColumn::Expiry),
             QStringLiteral("Does not expire"));

    tableOf(widget)->sortByColumn(expiry, Qt::DescendingOrder);
    QCOMPARE(cell(widget, 0, CertificateColumn::Name), QStringLiteral("Later"));
    QCOMPARE(cell(widget, 2, CertificateColumn::Name), QStringLiteral("Never"));
}

void TestCertificateListFilterBar::blankDaysLeftStayAtTheBottomBothWays()
{
    QSqlDatabase db = database();
    const QDate today = QDate::currentDate();
    // One overdue (a negative count), one in the future, one with nothing to
    // count to at all.
    QVERIFY(!seedCategorisedCertificate(db, QStringLiteral("c1"), m_vesselId,
                                        QStringLiteral("Lapsed"), QStringLiteral("STATUTORY"),
                                        today.addYears(-5), today.addDays(-7))
                 .isEmpty());
    QVERIFY(!seedCategorisedCertificate(db, QStringLiteral("c2"), m_vesselId,
                                        QStringLiteral("Ahead"), QStringLiteral("STATUTORY"),
                                        today, today.addDays(400))
                 .isEmpty());
    QVERIFY(!seedCategorisedCertificate(db, QStringLiteral("c3"), m_vesselId,
                                        QStringLiteral("Never"), QStringLiteral("STATUTORY"),
                                        today, QDate())
                 .isEmpty());

    BUILD_WIDGET();

    const int days = static_cast<int>(CertificateColumn::DaysLeft);

    tableOf(widget)->sortByColumn(days, Qt::AscendingOrder);
    QCOMPARE(cell(widget, 0, CertificateColumn::Name), QStringLiteral("Lapsed"));
    QCOMPARE(cell(widget, 2, CertificateColumn::Name), QStringLiteral("Never"));
    QVERIFY(cell(widget, 2, CertificateColumn::DaysLeft).isEmpty());

    tableOf(widget)->sortByColumn(days, Qt::DescendingOrder);
    QCOMPARE(cell(widget, 0, CertificateColumn::Name), QStringLiteral("Ahead"));
    QCOMPARE(cell(widget, 2, CertificateColumn::Name), QStringLiteral("Never"));
}

void TestCertificateListFilterBar::theAttachedColumnShowsTheDateTheDocumentArrived()
{
    seedThree();
    QSqlDatabase db = database();

    // Stored as an instant in UTC; shown as a calendar date in local time.
    // Noon is deliberate: it is the same calendar day in every time zone, so
    // this test does not depend on where the machine running it is.
    const QDateTime attached = QDateTime(QDate(2026, 4, 9), QTime(12, 0), QTimeZone::UTC);
    QVERIFY(!seedAttachment(db, QStringLiteral("a1"), QStringLiteral("c1"),
                            QStringLiteral("v1/load-line.pdf"), attached)
                 .isEmpty());

    BUILD_WIDGET();

    tableOf(widget)->sortByColumn(static_cast<int>(CertificateColumn::ListNumber),
                                 Qt::AscendingOrder);

    // §5: a date column of its own, filled from the attachment row's
    // created_at, and a tooltip on the paperclip saying the same thing.
    QCOMPARE(cell(widget, 0, CertificateColumn::Name), QStringLiteral("Load Line"));
    const QString shown = HouseDate::text(attached.toLocalTime().date());
    QCOMPARE(cell(widget, 0, CertificateColumn::Attached), shown);

    QTableWidgetItem* clip =
        tableOf(widget)->item(0, static_cast<int>(CertificateColumn::Attachment));
    QVERIFY(clip != nullptr);
    QVERIFY2(clip->toolTip().contains(shown), qPrintable(clip->toolTip()));

    // The other two have neither.
    QVERIFY(cell(widget, 1, CertificateColumn::Attached).isEmpty());
    QVERIFY(cell(widget, 2, CertificateColumn::Attached).isEmpty());
}

QTEST_MAIN(TestCertificateListFilterBar)
#include "tst_CertificateListFilterBar.moc"
