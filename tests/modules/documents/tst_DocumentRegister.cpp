#include "DocumentHistoryTestSupport.h"

#include "modules/documents/ui/DocumentRegisterActions.h"
#include "modules/documents/ui/DocumentRegisterFilter.h"
#include "modules/documents/ui/DocumentRegisterModel.h"
#include "modules/documents/ui/DocumentRegisterView.h"

#include <QComboBox>
#include <QLineEdit>
#include <QTableView>
#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;

// **The register** (document-control-register-spec.md §3.7, §9): the list of
// controlled documents Port State Control compares with what is on board.
//
// Which is why the columns, the sort and each filter are tested one at a
// time, and why the CSV export is checked for its **content**: a register
// handed over with a document missing from it is the failure that matters.
class TestDocumentRegister : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void itHasTheTenColumnsInOrder();
    void aRowSaysWhatTheDocumentIs();
    void revisionsSortAsNumbersNotAsText();
    void datesSortAsDates();

    void theKindFilterNarrowsToOneKind();
    void theOwnerFilterNarrowsToOneDepartment();
    void theStatusFilterNarrowsToOneStatus();
    void theReviewFilterFindsWhatIsDue();
    void theTextFilterMatchesNumberAndTitle();
    void theFiltersCombine();

    void theViewOffersOnlyTheChoicesInTheTable();
    void theCsvCarriesTheHeadingAndEveryShownRow();
    void theCsvFollowsTheFilter();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    // A File document with a number, an owner and a published revision — the
    // shortest route to a register row with something in every column.
    QString registeredDocument(Stack& s, const QString& name, const QString& number,
                               const QString& ownerId, const QDate& effective,
                               int intervalMonths, SpaceKind kind = SpaceKind::File);

    QStringList columnOf(const QAbstractItemModel* model, int column);

    QString m_connectionName;
};

void TestDocumentRegister::init()
{
    m_connectionName = QStringLiteral("register_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
}

void TestDocumentRegister::cleanup()
{
    closeDatabase(m_connectionName);
}

QString TestDocumentRegister::registeredDocument(Stack& s, const QString& name,
                                                 const QString& number,
                                                 const QString& ownerId,
                                                 const QDate& effective, int intervalMonths,
                                                 SpaceKind kind)
{
    QString documentId;
    if (!addDocument(s, name, kind, &documentId)) {
        qWarning() << "could not add the document:" << s.spaceWrites.errorString();
        return QString();
    }

    if (effective.isValid()) {
        if (kind == SpaceKind::File) {
            if (!s.filePublisher.upload(documentId, QStringLiteral("plan.pdf"),
                                        QByteArrayLiteral("%PDF-1.4"),
                                        QStringLiteral("application/pdf"), QString(),
                                        QString())) {
                return QString();
            }
            DocumentRevisionControl control = anyControl(s);
            control.effectiveDate           = effective;
            if (!s.filePublisher.publish(documentId, QStringLiteral("First issue"), control)) {
                qWarning() << "could not publish:" << s.filePublisher.errorString();
                return QString();
            }
        } else {
            QString pageId;
            if (!s.pages.create(documentId, QString(), QStringLiteral("Chapter 1"), &pageId)
                || !s.pages.saveDraft(pageId, QStringLiteral("Chapter 1"),
                                      paragraph(QStringLiteral("Text")))) {
                return QString();
            }
            DocumentRevisionControl control = anyControl(s);
            control.effectiveDate           = effective;
            const bool published =
                kind == SpaceKind::Manual
                    ? s.publisher.publishManual(documentId, QStringLiteral("First issue"),
                                                control)
                    : s.publisher.publishPage(pageId, QStringLiteral("First issue"), control);
            if (!published) {
                qWarning() << "could not publish:" << s.publisher.errorString();
                return QString();
            }
        }
    }

    DocumentControlWrites::Properties properties;
    properties.documentNumber       = number;
    properties.ownerDepartmentId    = ownerId;
    properties.reviewIntervalMonths = intervalMonths;
    if (!s.controlWrites.saveProperties(documentId, properties)) {
        qWarning() << "could not save the properties:" << s.controlWrites.errorString();
        return QString();
    }
    return documentId;
}

QStringList TestDocumentRegister::columnOf(const QAbstractItemModel* model, int column)
{
    QStringList values;
    for (int row = 0; row < model->rowCount(); ++row) {
        values << model->index(row, column).data(Qt::DisplayRole).toString();
    }
    return values;
}

void TestDocumentRegister::itHasTheTenColumnsInOrder()
{
    DocumentRegisterModel model;
    QCOMPARE(model.columnCount(), 10);

    // §3.7, in the order the spec writes them: `No. · Title · Kind · Rev ·
    // Effective · Change type · Owner · Applies to · Next review · Status`.
    const QStringList expected{QStringLiteral("No."),         QStringLiteral("Title"),
                               QStringLiteral("Kind"),        QStringLiteral("Rev"),
                               QStringLiteral("Effective"),   QStringLiteral("Change type"),
                               QStringLiteral("Owner"),       QStringLiteral("Applies to"),
                               QStringLiteral("Next review"), QStringLiteral("Status")};
    QStringList headings;
    for (int column = 0; column < model.columnCount(); ++column) {
        headings << model.headerData(column, Qt::Horizontal).toString();
    }
    QCOMPARE(headings, expected);
}

void TestDocumentRegister::aRowSaysWhatTheDocumentIs()
{
    Stack s(database(), officeContext());

    QString ownerId;
    QVERIFY(s.lookups.add(LookupList::documentDepartment(), QStringLiteral("Deck"), &ownerId));

    const QString documentId = registeredDocument(s, QStringLiteral("GA Plan"),
                                                  QStringLiteral("SMS-DM-02"), ownerId,
                                                  QDate(2026, 1, 15), 12);
    QVERIFY(!documentId.isEmpty());

    QList<DocumentRegisterReader::Row> rows;
    QVERIFY(s.registerReader.rows(QString(), false, QDate(2026, 12, 5), &rows));
    QCOMPARE(rows.size(), 1);

    DocumentRegisterModel model;
    model.setRows(rows);

    QCOMPARE(model.cellText(0, DocumentRegisterModel::Number), QStringLiteral("SMS-DM-02"));
    QCOMPARE(model.cellText(0, DocumentRegisterModel::Title), QStringLiteral("GA Plan"));
    QCOMPARE(model.cellText(0, DocumentRegisterModel::Kind),
             QStringLiteral("File document"));
    // Rev 0, because the document was created in this step (§6).
    QCOMPARE(model.cellText(0, DocumentRegisterModel::Revision), QStringLiteral("Rev 0"));
    QCOMPARE(model.cellText(0, DocumentRegisterModel::Effective),
             QStringLiteral("15 Jan 2026"));
    QCOMPARE(model.cellText(0, DocumentRegisterModel::Owner), QStringLiteral("Deck"));
    QCOMPARE(model.cellText(0, DocumentRegisterModel::AppliesTo),
             QStringLiteral("All vessels"));
    QCOMPARE(model.cellText(0, DocumentRegisterModel::NextReview),
             QStringLiteral("15 Jan 2027"));
    QCOMPARE(model.cellText(0, DocumentRegisterModel::Status), QStringLiteral("Published"));

    // And the row carries the id, so a double-click can open the document
    // without the table having to look it up again (§3.7).
    QCOMPARE(model.index(0, 0).data(DocumentRegisterModel::DocumentIdRole).toString(),
             documentId);
}

void TestDocumentRegister::revisionsSortAsNumbersNotAsText()
{
    Stack s(database(), officeContext());

    // Rev 0 and Rev 10 in the same table: as text, "Rev 10" sorts before
    // "Rev 2", which is why every cell answers SortRole with a value that
    // sorts properly.
    QString tenId;
    QVERIFY(addDocument(s, QStringLiteral("Ten"), SpaceKind::File, &tenId));
    for (int issue = 0; issue <= 10; ++issue) {
        QVERIFY(s.filePublisher.upload(tenId, QStringLiteral("plan.pdf"),
                                       QByteArray("%PDF ") + QByteArray::number(issue),
                                       QStringLiteral("application/pdf"), QString(),
                                       QString()));
        QVERIFY(s.filePublisher.publish(tenId, QStringLiteral("Issue"), anyControl(s)));
    }
    QVERIFY(!registeredDocument(s, QStringLiteral("Zero"), QStringLiteral("Z"), QString(),
                                QDate(2026, 1, 1), 0)
                 .isEmpty());

    QList<DocumentRegisterReader::Row> rows;
    QVERIFY(s.registerReader.rows(QString(), false, QDate(2026, 12, 5), &rows));

    auto* model = new DocumentRegisterModel;
    model->setRows(rows);
    DocumentRegisterFilter filter;
    filter.setSourceModel(model);
    filter.sort(DocumentRegisterModel::Revision, Qt::AscendingOrder);

    QCOMPARE(columnOf(&filter, DocumentRegisterModel::Revision),
             (QStringList{QStringLiteral("Rev 0"), QStringLiteral("Rev 10")}));
    delete model;
}

void TestDocumentRegister::datesSortAsDates()
{
    Stack s(database(), officeContext());

    // 1 February before 15 January is right as text and wrong as a date.
    QVERIFY(!registeredDocument(s, QStringLiteral("Later"), QStringLiteral("B"), QString(),
                                QDate(2026, 2, 1), 0)
                 .isEmpty());
    QVERIFY(!registeredDocument(s, QStringLiteral("Earlier"), QStringLiteral("A"), QString(),
                                QDate(2026, 1, 15), 0)
                 .isEmpty());

    QList<DocumentRegisterReader::Row> rows;
    QVERIFY(s.registerReader.rows(QString(), false, QDate(2026, 12, 5), &rows));

    auto* model = new DocumentRegisterModel;
    model->setRows(rows);
    DocumentRegisterFilter filter;
    filter.setSourceModel(model);
    filter.sort(DocumentRegisterModel::Effective, Qt::AscendingOrder);

    QCOMPARE(columnOf(&filter, DocumentRegisterModel::Title),
             (QStringList{QStringLiteral("Earlier"), QStringLiteral("Later")}));
    delete model;
}

void TestDocumentRegister::theKindFilterNarrowsToOneKind()
{
    Stack s(database(), officeContext());

    QVERIFY(!registeredDocument(s, QStringLiteral("A Manual"), QStringLiteral("M"), QString(),
                                QDate(2026, 1, 1), 0, SpaceKind::Manual)
                 .isEmpty());
    QVERIFY(!registeredDocument(s, QStringLiteral("A Plan"), QStringLiteral("P"), QString(),
                                QDate(2026, 1, 1), 0, SpaceKind::File)
                 .isEmpty());

    QList<DocumentRegisterReader::Row> rows;
    QVERIFY(s.registerReader.rows(QString(), false, QDate(2026, 12, 5), &rows));

    auto* model = new DocumentRegisterModel;
    model->setRows(rows);
    DocumentRegisterFilter filter;
    filter.setSourceModel(model);
    QCOMPARE(filter.rowCount(), 2);

    filter.setKind(QStringLiteral("File document"));
    QCOMPARE(columnOf(&filter, DocumentRegisterModel::Title),
             QStringList{QStringLiteral("A Plan")});

    filter.setKind(QString()); // the "any" choice
    QCOMPARE(filter.rowCount(), 2);
    delete model;
}

void TestDocumentRegister::theOwnerFilterNarrowsToOneDepartment()
{
    Stack s(database(), officeContext());

    QString deckId;
    QString engineId;
    QVERIFY(s.lookups.add(LookupList::documentDepartment(), QStringLiteral("Deck"), &deckId));
    QVERIFY(s.lookups.add(LookupList::documentDepartment(), QStringLiteral("Engine"),
                          &engineId));

    QVERIFY(!registeredDocument(s, QStringLiteral("Deck Plan"), QStringLiteral("D"), deckId,
                                QDate(2026, 1, 1), 0)
                 .isEmpty());
    QVERIFY(!registeredDocument(s, QStringLiteral("Engine Plan"), QStringLiteral("E"),
                                engineId, QDate(2026, 1, 1), 0)
                 .isEmpty());

    QList<DocumentRegisterReader::Row> rows;
    QVERIFY(s.registerReader.rows(QString(), false, QDate(2026, 12, 5), &rows));

    auto* model = new DocumentRegisterModel;
    model->setRows(rows);
    DocumentRegisterFilter filter;
    filter.setSourceModel(model);

    filter.setOwner(QStringLiteral("Engine"));
    QCOMPARE(columnOf(&filter, DocumentRegisterModel::Title),
             QStringList{QStringLiteral("Engine Plan")});
    delete model;
}

void TestDocumentRegister::theStatusFilterNarrowsToOneStatus()
{
    Stack s(database(), officeContext());

    QVERIFY(!registeredDocument(s, QStringLiteral("Published Plan"), QStringLiteral("P"),
                                QString(), QDate(2026, 1, 1), 0)
                 .isEmpty());
    QVERIFY(!registeredDocument(s, QStringLiteral("Draft Plan"), QStringLiteral("D"),
                                QString(), QDate(), 0)
                 .isEmpty());

    QList<DocumentRegisterReader::Row> rows;
    QVERIFY(s.registerReader.rows(QString(), false, QDate(2026, 12, 5), &rows));

    auto* model = new DocumentRegisterModel;
    model->setRows(rows);
    DocumentRegisterFilter filter;
    filter.setSourceModel(model);

    filter.setStatus(QStringLiteral("Draft"));
    QCOMPARE(columnOf(&filter, DocumentRegisterModel::Title),
             QStringList{QStringLiteral("Draft Plan")});

    filter.setStatus(QStringLiteral("Published"));
    QCOMPARE(columnOf(&filter, DocumentRegisterModel::Title),
             QStringList{QStringLiteral("Published Plan")});
    delete model;
}

void TestDocumentRegister::theReviewFilterFindsWhatIsDue()
{
    Stack s(database(), officeContext());

    // One overdue, one due within 30 days, one with a year to run.
    QVERIFY(!registeredDocument(s, QStringLiteral("Overdue"), QStringLiteral("O"), QString(),
                                QDate(2025, 1, 1), 12)
                 .isEmpty());
    QVERIFY(!registeredDocument(s, QStringLiteral("Due Soon"), QStringLiteral("S"), QString(),
                                QDate(2025, 12, 20), 12)
                 .isEmpty());
    QVERIFY(!registeredDocument(s, QStringLiteral("Not Yet"), QStringLiteral("N"), QString(),
                                QDate(2026, 11, 1), 12)
                 .isEmpty());

    QList<DocumentRegisterReader::Row> rows;
    QVERIFY(s.registerReader.rows(QString(), false, QDate(2026, 12, 5), &rows));

    auto* model = new DocumentRegisterModel;
    model->setRows(rows);
    DocumentRegisterFilter filter;
    filter.setSourceModel(model);

    filter.setReview(DocumentRegisterFilter::ReviewFilter::Overdue);
    QCOMPARE(columnOf(&filter, DocumentRegisterModel::Title),
             QStringList{QStringLiteral("Overdue")});

    // "Due or overdue" is the one the badge counts, so it is the one the
    // register offers as well (§3.6).
    filter.setReview(DocumentRegisterFilter::ReviewFilter::DueOrOverdue);
    QStringList due = columnOf(&filter, DocumentRegisterModel::Title);
    due.sort();
    QCOMPARE(due, (QStringList{QStringLiteral("Due Soon"), QStringLiteral("Overdue")}));

    filter.setReview(DocumentRegisterFilter::ReviewFilter::All);
    QCOMPARE(filter.rowCount(), 3);
    delete model;
}

void TestDocumentRegister::theTextFilterMatchesNumberAndTitle()
{
    Stack s(database(), officeContext());

    QVERIFY(!registeredDocument(s, QStringLiteral("Mooring Manual"),
                                QStringLiteral("SMS-DM-02"), QString(), QDate(2026, 1, 1), 0)
                 .isEmpty());
    QVERIFY(!registeredDocument(s, QStringLiteral("Bunkering Plan"),
                                QStringLiteral("SMS-EN-07"), QString(), QDate(2026, 1, 1), 0)
                 .isEmpty());

    QList<DocumentRegisterReader::Row> rows;
    QVERIFY(s.registerReader.rows(QString(), false, QDate(2026, 12, 5), &rows));

    auto* model = new DocumentRegisterModel;
    model->setRows(rows);
    DocumentRegisterFilter filter;
    filter.setSourceModel(model);

    // By number…
    filter.setText(QStringLiteral("EN-07"));
    QCOMPARE(columnOf(&filter, DocumentRegisterModel::Title),
             QStringList{QStringLiteral("Bunkering Plan")});

    // …and by title, case ignored, because nobody types a title exactly.
    filter.setText(QStringLiteral("mooring"));
    QCOMPARE(columnOf(&filter, DocumentRegisterModel::Title),
             QStringList{QStringLiteral("Mooring Manual")});

    // And not by anything else: a word that happens to be in another column
    // would make the box unpredictable.
    filter.setText(QStringLiteral("Published"));
    QCOMPARE(filter.rowCount(), 0);
    delete model;
}

void TestDocumentRegister::theFiltersCombine()
{
    Stack s(database(), officeContext());

    QString deckId;
    QVERIFY(s.lookups.add(LookupList::documentDepartment(), QStringLiteral("Deck"), &deckId));

    QVERIFY(!registeredDocument(s, QStringLiteral("Deck Manual"), QStringLiteral("A"), deckId,
                                QDate(2026, 1, 1), 0, SpaceKind::Manual)
                 .isEmpty());
    QVERIFY(!registeredDocument(s, QStringLiteral("Deck Plan"), QStringLiteral("B"), deckId,
                                QDate(2026, 1, 1), 0, SpaceKind::File)
                 .isEmpty());

    QList<DocumentRegisterReader::Row> rows;
    QVERIFY(s.registerReader.rows(QString(), false, QDate(2026, 12, 5), &rows));

    auto* model = new DocumentRegisterModel;
    model->setRows(rows);
    DocumentRegisterFilter filter;
    filter.setSourceModel(model);

    filter.setOwner(QStringLiteral("Deck"));
    filter.setKind(QStringLiteral("Manual"));
    filter.setText(QStringLiteral("Deck"));
    QCOMPARE(columnOf(&filter, DocumentRegisterModel::Title),
             QStringList{QStringLiteral("Deck Manual")});
    delete model;
}

void TestDocumentRegister::theViewOffersOnlyTheChoicesInTheTable()
{
    Stack s(database(), officeContext());

    QString deckId;
    QVERIFY(s.lookups.add(LookupList::documentDepartment(), QStringLiteral("Deck"), &deckId));
    QVERIFY(s.lookups.add(LookupList::documentDepartment(), QStringLiteral("Engine")));

    QVERIFY(!registeredDocument(s, QStringLiteral("Deck Plan"), QStringLiteral("D"), deckId,
                                QDate(2026, 1, 1), 0)
                 .isEmpty());

    QList<DocumentRegisterReader::Row> rows;
    QVERIFY(s.registerReader.rows(QString(), false, QDate(2026, 12, 5), &rows));

    DocumentRegisterView view;
    view.model()->setRows(rows);
    view.refresh(QStringLiteral("Company"));

    auto* owner = view.findChild<QComboBox*>(QStringLiteral("registerOwnerFilter"));
    QVERIFY(owner != nullptr);

    // Rebuilt from the rows in the table, not from the whole department list:
    // offering "Engine" when no document is owned by it is a filter that can
    // only empty the table.
    QStringList offered;
    for (int index = 0; index < owner->count(); ++index) {
        offered << owner->itemText(index);
    }
    QVERIFY2(offered.contains(QStringLiteral("Deck")), qPrintable(offered.join(u',')));
    QVERIFY2(!offered.contains(QStringLiteral("Engine")), qPrintable(offered.join(u',')));
}

void TestDocumentRegister::theCsvCarriesTheHeadingAndEveryShownRow()
{
    Stack s(database(), officeContext());

    QString deckId;
    QVERIFY(s.lookups.add(LookupList::documentDepartment(), QStringLiteral("Deck"), &deckId));
    QVERIFY(!registeredDocument(s, QStringLiteral("GA Plan"), QStringLiteral("SMS-DM-02"),
                                deckId, QDate(2026, 1, 15), 12)
                 .isEmpty());

    QList<DocumentRegisterReader::Row> rows;
    QVERIFY(s.registerReader.rows(QString(), false, QDate(2026, 12, 5), &rows));

    DocumentRegisterView view;
    view.model()->setRows(rows);
    view.refresh(QStringLiteral("Company"));

    const QList<QStringList> table = DocumentRegisterActions::csvTableOf(view.shownModel());
    QCOMPARE(table.size(), 2); // heading plus one document

    QCOMPARE(table.at(0).first(), QStringLiteral("No."));
    QCOMPARE(table.at(0).size(), 10);
    QCOMPARE(table.at(1),
             (QStringList{QStringLiteral("SMS-DM-02"), QStringLiteral("GA Plan"),
                          QStringLiteral("File document"), QStringLiteral("Rev 0"),
                          QStringLiteral("15 Jan 2026"), table.at(1).at(5),
                          QStringLiteral("Deck"), QStringLiteral("All vessels"),
                          QStringLiteral("15 Jan 2027"), QStringLiteral("Published")}));
}

void TestDocumentRegister::theCsvFollowsTheFilter()
{
    Stack s(database(), officeContext());

    QVERIFY(!registeredDocument(s, QStringLiteral("A Manual"), QStringLiteral("M"), QString(),
                                QDate(2026, 1, 1), 0, SpaceKind::Manual)
                 .isEmpty());
    QVERIFY(!registeredDocument(s, QStringLiteral("A Plan"), QStringLiteral("P"), QString(),
                                QDate(2026, 1, 1), 0, SpaceKind::File)
                 .isEmpty());

    QList<DocumentRegisterReader::Row> rows;
    QVERIFY(s.registerReader.rows(QString(), false, QDate(2026, 12, 5), &rows));

    DocumentRegisterView view;
    view.model()->setRows(rows);
    view.refresh(QStringLiteral("Company"));

    auto* kind = view.findChild<QComboBox*>(QStringLiteral("registerKindFilter"));
    QVERIFY(kind != nullptr);
    const int fileIndex = kind->findText(QStringLiteral("File document"));
    QVERIFY(fileIndex >= 0);
    kind->setCurrentIndex(fileIndex);

    // §3.7: the export writes what the register is **showing** — "a register
    // somebody has narrowed down is the list they meant to hand over".
    const QList<QStringList> table = DocumentRegisterActions::csvTableOf(view.shownModel());
    QCOMPARE(table.size(), 2);
    QCOMPARE(table.at(1).at(DocumentRegisterModel::Title), QStringLiteral("A Plan"));
}

QTEST_MAIN(TestDocumentRegister)
#include "tst_DocumentRegister.moc"
