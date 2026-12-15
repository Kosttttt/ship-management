#include "DocumentHistoryTestSupport.h"

#include "modules/documents/domain/DocumentRevisionLine.h"
#include "modules/documents/domain/DocumentFileVersion.h"
#include "modules/documents/service/DocumentAttachmentFiles.h"
#include "modules/documents/ui/DocumentFileActions.h"
#include "modules/documents/ui/DocumentFileHistoryDialog.h"
#include "modules/documents/ui/DocumentHistoryDialog.h"
#include "modules/documents/ui/DocumentRevisionDialog.h"
#include "modules/documents/ui/DocumentRevisionsDialog.h"

#include <QLabel>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;

// **Superseded revisions are marked** (document-control-register-spec.md
// §3.4, §9).
//
// The danger this guards against is somebody opening an old revision, not
// noticing, and working to a withdrawn instruction. So the mark is in three
// lists, the open revision carries a red bar, and a saved copy of an old file
// says `-SUPERSEDED` in its own name — because once the file is on a desktop
// the program has no further say in how it is read.
class TestDocumentSuperseded : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // The words themselves, which all three lists compose.
    void theMarkNamesTheCurrentRevisionAndItsDate();
    void theBarNamesTheCurrentRevision();
    void theFileNameGetsTheSuffixBeforeTheExtension();

    // The three lists.
    void pageHistoryMarksEveryOlderRevision();
    void theRecordOfRevisionsMarksEveryOlderRevision();
    void fileHistoryMarksEveryOlderVersion();

    // Open / Save as… of an old File version.
    void savingAnOldFileVersionNamesItSuperseded();
    void savingTheCurrentFileVersionKeepsItsName();

    // Opening one.
    void openingAnOldRevisionShowsTheBar();
    void openingTheCurrentRevisionShowsNoBar();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    QString m_connectionName;
};

void TestDocumentSuperseded::init()
{
    m_connectionName = QStringLiteral("superseded_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
}

void TestDocumentSuperseded::cleanup()
{
    closeDatabase(m_connectionName);
}

void TestDocumentSuperseded::theMarkNamesTheCurrentRevisionAndItsDate()
{
    // §3.4: "Superseded by Rev N · date". The date is the current revision's,
    // not the old one's — it answers "what should I be reading instead?"
    QCOMPARE(DocumentRevisionLine::supersededBy(3, QDate(2026, 11, 12)),
             QStringLiteral("Superseded by Rev 3 · 12 Nov 2026"));

    // Rev 0 is a real revision number (§6), so a document still on its first
    // issue says so rather than reading as "superseded by nothing".
    QCOMPARE(DocumentRevisionLine::supersededBy(0, QDate(2026, 11, 12)),
             QStringLiteral("Superseded by Rev 0 · 12 Nov 2026"));

    // No date to show: the mark still says which revision is current.
    QCOMPARE(DocumentRevisionLine::supersededBy(2, QDate()),
             QStringLiteral("Superseded by Rev 2"));
}

void TestDocumentSuperseded::theBarNamesTheCurrentRevision()
{
    QCOMPARE(DocumentRevisionLine::supersededBanner(3),
             QStringLiteral("SUPERSEDED — this is not the current revision. Current: Rev 3."));
}

void TestDocumentSuperseded::theFileNameGetsTheSuffixBeforeTheExtension()
{
    // §3.4: before the extension, so the file still opens in the program it
    // belongs to.
    QCOMPARE(DocumentRevisionLine::supersededFileName(QStringLiteral("ga.pdf")),
             QStringLiteral("ga-SUPERSEDED.pdf"));

    // The **last** dot, so a name with dots in it keeps its extension.
    QCOMPARE(DocumentRevisionLine::supersededFileName(QStringLiteral("rev.2.plan.pdf")),
             QStringLiteral("rev.2.plan-SUPERSEDED.pdf"));

    // No extension to go before: the suffix goes at the end.
    QCOMPARE(DocumentRevisionLine::supersededFileName(QStringLiteral("plan")),
             QStringLiteral("plan-SUPERSEDED"));

    // A name that is nothing but an extension is not one: ".hidden" is the
    // whole name, so the suffix follows it rather than splitting it.
    QCOMPARE(DocumentRevisionLine::supersededFileName(QStringLiteral(".hidden")),
             QStringLiteral(".hidden-SUPERSEDED"));
    QCOMPARE(DocumentRevisionLine::supersededFileName(QStringLiteral("plan.")),
             QStringLiteral("plan.-SUPERSEDED"));
}

void TestDocumentSuperseded::pageHistoryMarksEveryOlderRevision()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, &documentId));
    const QString pageId = publishThreeTimes(s, documentId, QStringLiteral("Circular 01"));
    QVERIFY(!pageId.isEmpty());

    std::optional<DocumentPage> page;
    QVERIFY(s.pages.findById(pageId, &page));
    QVERIFY(page.has_value());

    DocumentHistoryDialog dialog(s.history, s.restorer, s.images, s.sets, s.snapshots, s.pages);
    QVERIFY2(dialog.showFor(*page, QStringLiteral("Circular 01"), /*manualSpace=*/false,
                            /*editable=*/true),
             qPrintable(dialog.errorString()));

    auto* table = dialog.findChild<QTableWidget*>(QStringLiteral("pageHistoryTable"));
    QVERIFY(table != nullptr);
    QCOMPARE(table->rowCount(), 3);

    // Newest first, so row 0 is the one in force and the two below it are not.
    int statusColumn = -1;
    for (int column = 0; column < table->columnCount(); ++column) {
        if (table->horizontalHeaderItem(column)->text() == QStringLiteral("Status")) {
            statusColumn = column;
        }
    }
    QVERIFY2(statusColumn >= 0, "§3.4 asks History for a status of its own");

    QCOMPARE(table->item(0, statusColumn)->text(), QStringLiteral("Current"));
    QVERIFY2(table->item(1, statusColumn)->text().startsWith(
                 QStringLiteral("Superseded by Rev 2")),
             qPrintable(table->item(1, statusColumn)->text()));
    QVERIFY2(table->item(2, statusColumn)->text().startsWith(
                 QStringLiteral("Superseded by Rev 2")),
             "every older revision, not only the one just before the current");
}

void TestDocumentSuperseded::theRecordOfRevisionsMarksEveryOlderRevision()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &documentId));
    QString pageId;
    QVERIFY(s.pages.create(documentId, QString(), QStringLiteral("1 Mooring"), &pageId));

    for (int issue = 1; issue <= 3; ++issue) {
        const QString note = QStringLiteral("Issue %1").arg(issue);
        QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("1 Mooring"), paragraph(note)));
        QVERIFY2(s.publisher.publishManual(documentId, note, anyControl(s)),
                 qPrintable(s.publisher.errorString()));
    }

    std::optional<DocumentSpace> document;
    QVERIFY(s.spaces.findById(documentId, &document));
    QVERIFY(document.has_value());

    DocumentRevisionsDialog dialog(s.history, s.images, s.sets);
    QVERIFY2(dialog.showFor(*document), qPrintable(dialog.errorString()));

    auto* tree = dialog.findChild<QTreeWidget*>(QStringLiteral("recordOfRevisionsTree"));
    QVERIFY(tree != nullptr);
    QCOMPARE(tree->topLevelItemCount(), 3);

    // The top row is the revision in force; the two under it are marked.
    QStringList statuses;
    for (int row = 0; row < tree->topLevelItemCount(); ++row) {
        statuses << tree->topLevelItem(row)->text(2);
    }
    QCOMPARE(statuses.at(0), QStringLiteral("Current"));
    QVERIFY2(statuses.at(1).startsWith(QStringLiteral("Superseded by Rev 2")),
             qPrintable(statuses.at(1)));
    QVERIFY2(statuses.at(2).startsWith(QStringLiteral("Superseded by Rev 2")),
             qPrintable(statuses.at(2)));
}

void TestDocumentSuperseded::fileHistoryMarksEveryOlderVersion()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());

    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("GA Plan"), SpaceKind::File, &documentId));
    for (int issue = 1; issue <= 3; ++issue) {
        QVERIFY(s.filePublisher.upload(documentId, QStringLiteral("ga.pdf"),
                                       QByteArray("%PDF-1.4 ") + QByteArray::number(issue),
                                       QStringLiteral("application/pdf"), QString(),
                                       QString()));
        QVERIFY2(s.filePublisher.publish(documentId, QStringLiteral("Issue %1").arg(issue),
                                         anyControl(s)),
                 qPrintable(s.filePublisher.errorString()));
    }

    DocumentAttachmentFiles files(folder.path());
    DocumentFileActions     actions(s.filePublisher, s.fileVersions, files, s.revisions,
                                    s.lookups, nullptr);

    DocumentFileHistoryDialog dialog(s.filePublisher, actions);
    QVERIFY2(dialog.showFor(documentId, QStringLiteral("GA Plan"), QDate(2026, 11, 12)),
             qPrintable(dialog.errorString()));

    auto* table = dialog.findChild<QTableWidget*>();
    QVERIFY(table != nullptr);
    QCOMPARE(table->rowCount(), 3);

    int statusColumn = -1;
    for (int column = 0; column < table->columnCount(); ++column) {
        if (table->horizontalHeaderItem(column)->text() == QStringLiteral("Status")) {
            statusColumn = column;
        }
    }
    QVERIFY2(statusColumn >= 0, "§3.4 asks a File document's History for one too");

    QCOMPARE(table->item(0, statusColumn)->text(), QStringLiteral("Current"));
    QCOMPARE(table->item(1, statusColumn)->text(),
             QStringLiteral("Superseded by Rev 2 · 12 Nov 2026"));
    QCOMPARE(table->item(2, statusColumn)->text(),
             QStringLiteral("Superseded by Rev 2 · 12 Nov 2026"));
}

void TestDocumentSuperseded::savingAnOldFileVersionNamesItSuperseded()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());

    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("GA Plan"), SpaceKind::File, &documentId));
    for (int issue = 1; issue <= 2; ++issue) {
        QVERIFY(s.filePublisher.upload(documentId, QStringLiteral("ga.pdf"),
                                       QByteArray("%PDF-1.4 ") + QByteArray::number(issue),
                                       QStringLiteral("application/pdf"), QString(),
                                       QString()));
        QVERIFY(s.filePublisher.publish(documentId, QStringLiteral("Issue"), anyControl(s)));
    }

    QList<DocumentFileVersion> versions;
    QVERIFY(s.fileVersions.list(documentId, &versions));
    QCOMPARE(versions.size(), 2);

    DocumentAttachmentFiles files(folder.path());
    DocumentFileActions     actions(s.filePublisher, s.fileVersions, files, s.revisions,
                                    s.lookups, nullptr);

    // §3.4: Open and Save as… of an old version still work — an auditor may
    // ask for one — but the copy is named for what it is, because once the
    // file is off this machine the program has no further say in how it is
    // read. Newest first, so the second entry is the superseded one.
    QCOMPARE(actions.copyNameFor(versions.last().id),
             QStringLiteral("ga-SUPERSEDED.pdf"));
}

void TestDocumentSuperseded::savingTheCurrentFileVersionKeepsItsName()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());

    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("GA Plan"), SpaceKind::File, &documentId));
    QVERIFY(s.filePublisher.upload(documentId, QStringLiteral("ga.pdf"),
                                   QByteArrayLiteral("%PDF-1.4"),
                                   QStringLiteral("application/pdf"), QString(), QString()));
    QVERIFY(s.filePublisher.publish(documentId, QStringLiteral("Issue"), anyControl(s)));

    QList<DocumentFileVersion> versions;
    QVERIFY(s.fileVersions.list(documentId, &versions));
    QCOMPARE(versions.size(), 1);

    DocumentAttachmentFiles files(folder.path());
    DocumentFileActions     actions(s.filePublisher, s.fileVersions, files, s.revisions,
                                    s.lookups, nullptr);

    // The version in force keeps its own name: a suffix on the current file
    // would be a warning about nothing, and people stop reading those.
    QCOMPARE(actions.copyNameFor(versions.first().id), QStringLiteral("ga.pdf"));

    // And a version nobody has published yet is not superseded either — it
    // is the one waiting to be issued.
    QVERIFY(s.filePublisher.upload(documentId, QStringLiteral("ga.pdf"),
                                   QByteArrayLiteral("%PDF-1.4 next"),
                                   QStringLiteral("application/pdf"), QString(), QString()));
    QVERIFY(s.fileVersions.list(documentId, &versions));
    QCOMPARE(versions.size(), 2);
    QCOMPARE(actions.copyNameFor(versions.first().id), QStringLiteral("ga.pdf"));
}

void TestDocumentSuperseded::openingAnOldRevisionShowsTheBar()
{
    Stack s(database(), officeContext());

    // The dialog is built here rather than driven through History, because
    // what §3.4 asks for is that the bar is **there and visible** when a
    // banner is given — and a modal dialog cannot be exec'd in a test.
    DocumentRevisionDialog* dialog = DocumentRevisionDialog::view(
        QStringLiteral("Chapter 5 — Rev 1 of 03 Mar 2026"), QStringLiteral("Chapter 5"),
        paragraph(QStringLiteral("The old text")), s.images, nullptr,
        DocumentRevisionLine::supersededBanner(3));
    QVERIFY(dialog != nullptr);

    auto* bar = dialog->findChild<QLabel*>(QStringLiteral("revisionSupersededBar"));
    QVERIFY(bar != nullptr);
    QVERIFY2(bar->isVisibleTo(dialog), "§3.4: a red bar, not a line of grey text");
    QCOMPARE(bar->text(),
             QStringLiteral("SUPERSEDED — this is not the current revision. Current: Rev 3."));
    delete dialog;
}

void TestDocumentSuperseded::openingTheCurrentRevisionShowsNoBar()
{
    Stack s(database(), officeContext());

    DocumentRevisionDialog* dialog = DocumentRevisionDialog::view(
        QStringLiteral("Chapter 5 — Rev 3 of 12 Nov 2026"), QStringLiteral("Chapter 5"),
        paragraph(QStringLiteral("The current text")), s.images, nullptr);
    QVERIFY(dialog != nullptr);

    auto* bar = dialog->findChild<QLabel*>(QStringLiteral("revisionSupersededBar"));
    QVERIFY(bar != nullptr);
    QVERIFY2(!bar->isVisibleTo(dialog),
             "a warning shown on the revision in force would teach people to ignore it");
    delete dialog;
}

QTEST_MAIN(TestDocumentSuperseded)
#include "tst_DocumentSuperseded.moc"
