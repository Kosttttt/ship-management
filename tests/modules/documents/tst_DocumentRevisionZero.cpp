#include "DocumentHistoryTestSupport.h"

#include "modules/documents/domain/DocumentRevisionLine.h"
#include "modules/documents/ui/DocumentHistoryDialog.h"
#include "modules/documents/ui/DocumentKindIcons.h"
#include "modules/documents/ui/DocumentOverviewView.h"

#include <QLabel>
#include <QTableWidget>

#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;

// **Rev 0** (document-control-register-spec.md §6, §9): every document created
// from this step on numbers its first revision 0, and a 0 is a real revision
// number rather than a stand-in for "nothing published yet".
//
// The second half of this suite is the part §6 asks for in so many words —
// "search the module for every place where a revision number of 0 is read as
// 'no revision' and fix each one" — so these cases say what each of those
// places must show, and they were written before the fixes and seen to fail.
//
// All on temporary in-memory databases (CLAUDE.md §10.1).
class TestDocumentRevisionZero : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // §6: the numbering itself.
    void aNewCollectionPagePublishesAsRevZeroThenRevOne();
    void aNewManualPublishesAsRevZeroThenRevOne();
    void aNewFileDocumentPublishesAsRevZeroThenRevOne();
    void aDocumentThatAlreadyExistedKeepsCountingFromItsHighestNumber();
    void aDocumentThatAlreadyExistedStartsAtRevOneWhenItNeverPublished();

    // §6: the places that used to read 0 as "no revision".
    void revZeroReadsAsRevZero();
    void aManualPageAtRevZeroShowsTheManualsNumberNotItsOwn();
    void historyCarriesRevZeroAsTheManualsNumber();
    void theHistoryTableShowsRevZeroInTheManualRevColumn();
    void theTreeTooltipSaysRevZero();
    void theOverviewSubtitleSaysRevZero();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    // Makes a document look like one that existed before migration 018, which
    // is what the column's DEFAULT 1 does on a real upgrade: its published
    // history is never renumbered (§6).
    bool makePreexisting(const QString& documentId);

    QString m_connectionName;
};

void TestDocumentRevisionZero::init()
{
    m_connectionName = QStringLiteral("revzero_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
}

void TestDocumentRevisionZero::cleanup()
{
    closeDatabase(m_connectionName);
}

bool TestDocumentRevisionZero::makePreexisting(const QString& documentId)
{
    QSqlDatabase db = database();
    QSqlQuery    update(db);
    update.prepare(QStringLiteral(
        "UPDATE document_space SET first_revision_number = 1 WHERE id = ?"));
    update.addBindValue(documentId);
    return update.exec();
}

void TestDocumentRevisionZero::aNewCollectionPagePublishesAsRevZeroThenRevOne()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, &documentId));
    QString pageId;
    QVERIFY(s.pages.create(documentId, QString(), QStringLiteral("Circular 01"), &pageId));

    QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("Circular 01"),
                              paragraph(QStringLiteral("First issue"))));
    QVERIFY2(s.publisher.publishPage(pageId, QStringLiteral("First issue"), anyControl(s)),
             qPrintable(s.publisher.errorString()));

    QList<DocumentHistoryReader::PageHistoryEntry> history;
    QVERIFY(s.history.listPageHistory(pageId, &history));
    QCOMPARE(history.size(), 1);
    // The first issue of a document created from this step on is Rev 0.
    QCOMPARE(history.at(0).revision.number, 0);

    QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("Circular 01"),
                              paragraph(QStringLiteral("Second issue"))));
    QVERIFY2(s.publisher.publishPage(pageId, QStringLiteral("Second issue"), anyControl(s)),
             qPrintable(s.publisher.errorString()));

    QVERIFY(s.history.listPageHistory(pageId, &history));
    QCOMPARE(history.size(), 2);
    QCOMPARE(history.at(0).revision.number, 1);
}

void TestDocumentRevisionZero::aNewManualPublishesAsRevZeroThenRevOne()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &documentId));
    QString pageId;
    QVERIFY(s.pages.create(documentId, QString(), QStringLiteral("1 Mooring"), &pageId));
    QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("1 Mooring"),
                              paragraph(QStringLiteral("Make fast"))));

    int number = -1;
    QVERIFY2(s.publisher.publishManual(documentId, QStringLiteral("First issue"), anyControl(s), &number),
             qPrintable(s.publisher.errorString()));
    QCOMPARE(number, 0);

    QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("1 Mooring"),
                              paragraph(QStringLiteral("Make fast forward and aft"))));
    QVERIFY2(s.publisher.publishManual(documentId, QStringLiteral("Second issue"), anyControl(s), &number),
             qPrintable(s.publisher.errorString()));
    QCOMPARE(number, 1);
}

void TestDocumentRevisionZero::aNewFileDocumentPublishesAsRevZeroThenRevOne()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("General Arrangement"), SpaceKind::File, &documentId));

    QVERIFY2(s.filePublisher.upload(documentId, QStringLiteral("ga.pdf"),
                                    QByteArrayLiteral("%PDF-1.4 first"),
                                    QStringLiteral("application/pdf"), QString(), QString()),
             qPrintable(s.filePublisher.errorString()));
    int number = -1;
    QVERIFY2(s.filePublisher.publish(documentId, QStringLiteral("First issue"), anyControl(s), &number),
             qPrintable(s.filePublisher.errorString()));
    QCOMPARE(number, 0);

    QVERIFY(s.filePublisher.upload(documentId, QStringLiteral("ga.pdf"),
                                   QByteArrayLiteral("%PDF-1.4 second"),
                                   QStringLiteral("application/pdf"), QString(), QString()));
    QVERIFY2(s.filePublisher.publish(documentId, QStringLiteral("Second issue"), anyControl(s), &number),
             qPrintable(s.filePublisher.errorString()));
    QCOMPARE(number, 1);
}

void TestDocumentRevisionZero::aDocumentThatAlreadyExistedKeepsCountingFromItsHighestNumber()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Safety Manual"), SpaceKind::Manual, &documentId));
    QVERIFY(makePreexisting(documentId));

    QString pageId;
    QVERIFY(s.pages.create(documentId, QString(), QStringLiteral("1 Drills"), &pageId));
    QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("1 Drills"),
                              paragraph(QStringLiteral("Weekly"))));

    int number = -1;
    QVERIFY2(s.publisher.publishManual(documentId, QStringLiteral("Rev 1"), anyControl(s), &number),
             qPrintable(s.publisher.errorString()));
    // Its history started at Rev 1 before this step, so it carries on from
    // there — renumbering a published record is not something this program
    // may do (§6).
    QCOMPARE(number, 1);

    QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("1 Drills"),
                              paragraph(QStringLiteral("Weekly and monthly"))));
    QVERIFY2(s.publisher.publishManual(documentId, QStringLiteral("Rev 2"), anyControl(s), &number),
             qPrintable(s.publisher.errorString()));
    QCOMPARE(number, 2);
}

void TestDocumentRevisionZero::aDocumentThatAlreadyExistedStartsAtRevOneWhenItNeverPublished()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Old Circulars"), SpaceKind::Collection, &documentId));
    QVERIFY(makePreexisting(documentId));

    QString pageId;
    QVERIFY(s.pages.create(documentId, QString(), QStringLiteral("Circular 01"), &pageId));
    QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("Circular 01"),
                              paragraph(QStringLiteral("One"))));
    QVERIFY2(s.publisher.publishPage(pageId, QStringLiteral("One"), anyControl(s)),
             qPrintable(s.publisher.errorString()));

    QList<DocumentHistoryReader::PageHistoryEntry> history;
    QVERIFY(s.history.listPageHistory(pageId, &history));
    QCOMPARE(history.size(), 1);
    // A document that existed before 018 but had never been published starts
    // at Rev 1, which is where it would have started before this step.
    QCOMPARE(history.at(0).revision.number, 1);
}

void TestDocumentRevisionZero::revZeroReadsAsRevZero()
{
    // The label itself: "Rev 0" is a revision, not an empty string (§3.2).
    QCOMPARE(DocumentRevisionLine::label(0), QStringLiteral("Rev 0"));
    QCOMPARE(DocumentRevisionLine::label(3), QStringLiteral("Rev 3"));
}

void TestDocumentRevisionZero::aManualPageAtRevZeroShowsTheManualsNumberNotItsOwn()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &documentId));
    QString pageId;
    QVERIFY(s.pages.create(documentId, QString(), QStringLiteral("1 Mooring"), &pageId));
    QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("1 Mooring"),
                              paragraph(QStringLiteral("Make fast"))));
    QVERIFY2(s.publisher.publishManual(documentId, QStringLiteral("First issue"), anyControl(s), nullptr),
             qPrintable(s.publisher.errorString()));

    std::optional<DocumentPage> page;
    QVERIFY(s.pages.findById(pageId, &page));
    QVERIFY(page.has_value());

    DocumentPageState state;
    QVERIFY2(s.revisions.stateFor(*page, true, &state), qPrintable(s.revisions.errorString()));

    // The manual published Rev 0, and the page's own revision is also 0 here
    // — so this case would pass by accident if the manual's number were
    // simply ignored. The point is that the manual's number is **present**:
    // the sentinel it used to be would have left it absent and fallen back
    // to the page's own count.
    QVERIFY(state.manualNumber.has_value());
    QCOMPARE(state.manualNumber.value(), 0);
    QCOMPARE(state.displayNumber(), 0);
    QCOMPARE(DocumentRevisionLine::label(state.displayNumber()), QStringLiteral("Rev 0"));
}

void TestDocumentRevisionZero::historyCarriesRevZeroAsTheManualsNumber()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &documentId));
    QString pageId;
    QVERIFY(s.pages.create(documentId, QString(), QStringLiteral("1 Mooring"), &pageId));
    QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("1 Mooring"),
                              paragraph(QStringLiteral("Make fast"))));
    QVERIFY2(s.publisher.publishManual(documentId, QStringLiteral("First issue"), anyControl(s), nullptr),
             qPrintable(s.publisher.errorString()));

    QList<DocumentHistoryReader::PageHistoryEntry> history;
    QVERIFY2(s.history.listPageHistory(pageId, &history), qPrintable(s.history.errorString()));
    QCOMPARE(history.size(), 1);

    // **A Manual revision of 0 is a Manual revision.** The history list shows
    // the manual's number for a page of a manual, and the reader used to
    // carry it as a plain int defaulting to 0 — so Rev 0 of a manual was
    // indistinguishable from "this page is in a Collection".
    QVERIFY(history.at(0).manualNumber.has_value());
    QCOMPARE(history.at(0).manualNumber.value(), 0);

    // And a Collection page genuinely has none.
    QString collectionId;
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, &collectionId));
    const QString circularId = publishThreeTimes(s, collectionId, QStringLiteral("Circular 01"));
    QVERIFY(!circularId.isEmpty());

    QVERIFY(s.history.listPageHistory(circularId, &history));
    QVERIFY(!history.isEmpty());
    QVERIFY(!history.at(0).manualNumber.has_value());
}

void TestDocumentRevisionZero::theHistoryTableShowsRevZeroInTheManualRevColumn()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &documentId));
    QString pageId;
    QVERIFY(s.pages.create(documentId, QString(), QStringLiteral("1 Mooring"), &pageId));
    QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("1 Mooring"),
                              paragraph(QStringLiteral("Make fast"))));
    QVERIFY2(s.publisher.publishManual(documentId, QStringLiteral("First issue"), anyControl(s), nullptr),
             qPrintable(s.publisher.errorString()));

    std::optional<DocumentPage> page;
    QVERIFY(s.pages.findById(pageId, &page));
    QVERIFY(page.has_value());

    DocumentHistoryDialog dialog(s.history, s.restorer, s.images, s.sets, s.snapshots, s.pages);
    QVERIFY2(dialog.showFor(*page, QStringLiteral("1 Mooring"), true, true),
             qPrintable(dialog.errorString()));

    QTableWidget* table = dialog.findChild<QTableWidget*>();
    QVERIFY(table != nullptr);
    QCOMPARE(table->rowCount(), 1);

    // **The display §9 asks to be proved.** The Manual rev column used to be
    // filled only when the number was greater than zero, so the first
    // revision of every document created from this step on showed an empty
    // cell where its revision should be — a controlled manual whose history
    // declines to say which revision it is at.
    QVERIFY(table->item(0, 1) != nullptr);
    QCOMPARE(table->item(0, 1)->text(), QStringLiteral("Rev 0"));
}

void TestDocumentRevisionZero::theTreeTooltipSaysRevZero()
{
    // §6, the second place a 0 was read as "no revision": the tooltip on the
    // library tree's icon. It was written only when the number was above
    // zero, so a Manual at Rev 0 — which from this step on is every new
    // Manual until its second issue — described itself as a manual with no
    // revision at all.
    QCOMPARE(DocumentKindIcons::tooltipFor(SpaceKind::Manual, 0),
             QStringLiteral("Manual · Rev 0"));

    // And a document that really has published nothing still says so, which
    // is why the number has to be able to be absent rather than be zero.
    QCOMPARE(DocumentKindIcons::tooltipFor(SpaceKind::Manual, std::nullopt),
             QStringLiteral("Manual"));
}

void TestDocumentRevisionZero::theOverviewSubtitleSaysRevZero()
{
    // §6, the third place: the middle column's subtitle for a document.
    // "Manual · not published yet" was shown for Rev 0 — the opposite of the
    // truth, over a table of contents the revision had just been issued for.
    DocumentOverviewView view;

    DocumentSpace document;
    document.name = QStringLiteral("Deck Manual");
    document.kind = SpaceKind::Manual;

    view.showDocument({QStringLiteral("Office")}, document,
                      QStringLiteral("Rev 0 · Content · effective 12 May 2024"), QString(),
                      ReviewUrgency::None, {});

    auto* subtitle = view.findChild<QLabel*>(QStringLiteral("overviewSubtitle"));
    QVERIFY(subtitle != nullptr);
    QCOMPARE(subtitle->text(),
             QStringLiteral("Manual · Rev 0 · Content · effective 12 May 2024"));

    // Nothing published at all is still said in words.
    view.showDocument({QStringLiteral("Office")}, document, QString(), QString(),
                      ReviewUrgency::None, {});
    QCOMPARE(subtitle->text(), QStringLiteral("Manual · not published yet"));
}

QTEST_MAIN(TestDocumentRevisionZero)
#include "tst_DocumentRevisionZero.moc"
