#include "DocumentAttachmentTestSupport.h"

#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;
using namespace DocumentAttachmentTestSupport;
using Change = DocumentAttachment::Change;

// Attachments following draft → publish
// (document-attachments-search-spec.md §1.2, §1.3, §1.5, §3).
//
// The rule every case here is about: **an attached form in a manual is a
// controlled document**, so adding one, uploading a new version of one or
// taking one away is an unpublished change to the page, and reading the page
// shows the files as they were published.
class TestDocumentAttachments : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // §1.2
    void attachingAFileMakesThePageUnpublished();
    void publishingRecordsExactlyThatVersion();
    void aNewVersionIsNotPublishedUntilThePageIs();
    void removingAPublishedFileWaitsForThePublishThatRemovesIt();
    void undoingARemovalBeforePublishKeepsTheFile();
    void aNeverPublishedFileIsDeletedOutright();
    void anOldRevisionKeepsTheVersionItWasPublishedWith();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    QString m_connectionName;
};

void TestDocumentAttachments::init()
{
    m_connectionName = QStringLiteral("docatt_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
}

void TestDocumentAttachments::cleanup()
{
    closeDatabase(m_connectionName);
}

void TestDocumentAttachments::attachingAFileMakesThePageUnpublished()
{
    Stack         s(database(), officeContext());
    PublishedPage page;
    QVERIFY(makePublishedCollectionPage(s, QStringLiteral("Circulars"),
                                        QStringLiteral("Circular 01"), &page));

    // Published, with no draft and no files: nothing outstanding.
    bool changed = true;
    QVERIFY(s.attachments.pageHasUnpublishedChanges(page.pageId, &changed));
    QVERIFY(!changed);

    QVERIFY2(s.attachments.add(page.pageId, QStringLiteral("Fire_drill_form.docx"),
                               QStringLiteral("The drill record sheet"),
                               fileOf(QStringLiteral("v1")), QStringLiteral("application/msword"),
                               nullptr),
             qPrintable(s.attachments.errorString()));

    // §1.2: exactly like editing its text.
    QVERIFY(s.attachments.pageHasUnpublishedChanges(page.pageId, &changed));
    QVERIFY2(changed, "attaching a file is an unpublished change to the page");

    QList<DocumentAttachment> attachments;
    QVERIFY(s.attachments.listForPage(page.pageId, &attachments));
    QCOMPARE(attachments.size(), 1);
    QCOMPARE(attachments.first().name, QStringLiteral("Fire_drill_form.docx"));
    QCOMPARE(attachments.first().description, QStringLiteral("The drill record sheet"));
    QCOMPARE(attachments.first().latest.sequence, 1);
    QCOMPARE(attachments.first().change(), Change::Added);
}

void TestDocumentAttachments::publishingRecordsExactlyThatVersion()
{
    Stack         s(database(), officeContext());
    PublishedPage page;
    QVERIFY(makePublishedCollectionPage(s, QStringLiteral("Circulars"),
                                        QStringLiteral("Circular 01"), &page));

    QVERIFY(s.attachments.add(page.pageId, QStringLiteral("Form.docx"), QString(),
                              fileOf(QStringLiteral("v1")), QString(), nullptr));
    QVERIFY2(s.publisher.publishPage(page.pageId, QStringLiteral("Form attached"), anyControl(s)),
             qPrintable(s.publisher.errorString()));

    // The revision records that version, and nothing else (§1.2).
    QList<DocumentHistoryReader::PageHistoryEntry> history;
    QVERIFY(s.history.listPageHistory(page.pageId, &history));
    QCOMPARE(history.size(), 2);

    QList<DocumentAttachmentSets::PublishedAttachment> set;
    QVERIFY(s.sets.listForRevision(history.at(0).revision.id, &set));
    QCOMPARE(set.size(), 1);
    QCOMPARE(set.first().name, QStringLiteral("Form.docx"));
    QCOMPARE(set.first().sequence, 1);

    // Rev 1 was published before the file existed, so it has none.
    QVERIFY(s.sets.listForRevision(history.at(1).revision.id, &set));
    QVERIFY(set.isEmpty());

    // And the page is settled again.
    bool changed = true;
    QVERIFY(s.attachments.pageHasUnpublishedChanges(page.pageId, &changed));
    QVERIFY(!changed);

    QList<DocumentAttachment> attachments;
    QVERIFY(s.attachments.listForPage(page.pageId, &attachments));
    QCOMPARE(attachments.first().change(), Change::None);
    QCOMPARE(attachments.first().published.sequence, 1);
}

void TestDocumentAttachments::aNewVersionIsNotPublishedUntilThePageIs()
{
    Stack         s(database(), officeContext());
    PublishedPage page;
    QVERIFY(makePublishedCollectionPage(s, QStringLiteral("Circulars"),
                                        QStringLiteral("Circular 01"), &page));

    QString attachmentId;
    QVERIFY(s.attachments.add(page.pageId, QStringLiteral("Form.docx"), QString(),
                              fileOf(QStringLiteral("version one")), QString(), &attachmentId));
    QVERIFY(s.publisher.publishPage(page.pageId, QString(), anyControl(s)));

    QVERIFY2(s.attachments.addVersion(attachmentId, QStringLiteral("Form.docx"),
                                      fileOf(QStringLiteral("version two")), QString(),
                                      QStringLiteral("Reworded section 3"), nullptr),
             qPrintable(s.attachments.errorString()));

    QList<DocumentAttachment> attachments;
    QVERIFY(s.attachments.listForPage(page.pageId, &attachments));
    QCOMPARE(attachments.first().latest.sequence, 2);
    // **Reading still shows v1** until the page is published (§1.2).
    QCOMPARE(attachments.first().published.sequence, 1);
    QCOMPARE(attachments.first().change(), Change::NewVersion);

    bool changed = false;
    QVERIFY(s.attachments.pageHasUnpublishedChanges(page.pageId, &changed));
    QVERIFY(changed);

    // The published set is still v1's.
    QList<DocumentHistoryReader::PageHistoryEntry> history;
    QVERIFY(s.history.listPageHistory(page.pageId, &history));
    QList<DocumentAttachmentSets::PublishedAttachment> set;
    QVERIFY(s.sets.listForRevision(history.at(0).revision.id, &set));
    QCOMPARE(set.first().sequence, 1);

    QVERIFY(s.publisher.publishPage(page.pageId, QStringLiteral("Form v2"), anyControl(s)));
    QVERIFY(s.attachments.listForPage(page.pageId, &attachments));
    QCOMPARE(attachments.first().published.sequence, 2);
    QCOMPARE(attachments.first().change(), Change::None);
}

void TestDocumentAttachments::removingAPublishedFileWaitsForThePublishThatRemovesIt()
{
    Stack         s(database(), officeContext());
    PublishedPage page;
    QVERIFY(makePublishedCollectionPage(s, QStringLiteral("Circulars"),
                                        QStringLiteral("Circular 01"), &page));

    QString attachmentId;
    QVERIFY(s.attachments.add(page.pageId, QStringLiteral("Old_form.doc"), QString(),
                              fileOf(QStringLiteral("old")), QString(), &attachmentId));
    QVERIFY(s.publisher.publishPage(page.pageId, QString(), anyControl(s)));

    QVERIFY2(s.attachmentRemovals.setRemovePending(attachmentId, true),
             qPrintable(s.attachmentRemovals.errorString()));
    QVERIFY2(!s.attachmentRemovals.deletedOutright(),
             "a published file waits for the revision that removes it");

    // Still there, and still published, until that revision (§1.2).
    QList<DocumentAttachment> attachments;
    QVERIFY(s.attachments.listForPage(page.pageId, &attachments));
    QCOMPARE(attachments.size(), 1);
    QVERIFY(attachments.first().removePending);
    QCOMPARE(attachments.first().change(), Change::Removed);
    QCOMPARE(attachments.first().published.sequence, 1);

    QVERIFY(s.publisher.publishPage(page.pageId, QStringLiteral("Old form withdrawn"), anyControl(s)));

    // Now it is gone from the page, and the new revision does not list it.
    QVERIFY(s.attachments.listForPage(page.pageId, &attachments));
    QVERIFY(attachments.isEmpty());

    QList<DocumentHistoryReader::PageHistoryEntry> history;
    QVERIFY(s.history.listPageHistory(page.pageId, &history));
    QList<DocumentAttachmentSets::PublishedAttachment> set;
    QVERIFY(s.sets.listForRevision(history.at(0).revision.id, &set));
    QVERIFY(set.isEmpty());

    // But the revision that had it still hands it out, which is the whole
    // point of recording the set.
    QVERIFY(s.sets.listForRevision(history.at(1).revision.id, &set));
    QCOMPARE(set.size(), 1);
    QCOMPARE(set.first().name, QStringLiteral("Old_form.doc"));
}

void TestDocumentAttachments::undoingARemovalBeforePublishKeepsTheFile()
{
    Stack         s(database(), officeContext());
    PublishedPage page;
    QVERIFY(makePublishedCollectionPage(s, QStringLiteral("Circulars"),
                                        QStringLiteral("Circular 01"), &page));

    QString attachmentId;
    QVERIFY(s.attachments.add(page.pageId, QStringLiteral("Form.docx"), QString(),
                              fileOf(QStringLiteral("keep me")), QString(), &attachmentId));
    QVERIFY(s.publisher.publishPage(page.pageId, QString(), anyControl(s)));

    QVERIFY(s.attachmentRemovals.setRemovePending(attachmentId, true));
    QVERIFY(s.attachmentRemovals.setRemovePending(attachmentId, false));

    QList<DocumentAttachment> attachments;
    QVERIFY(s.attachments.listForPage(page.pageId, &attachments));
    QCOMPARE(attachments.size(), 1);
    QVERIFY(!attachments.first().removePending);
    QCOMPARE(attachments.first().change(), Change::None);

    // Nothing to publish, because nothing ended up changing.
    bool changed = true;
    QVERIFY(s.attachments.pageHasUnpublishedChanges(page.pageId, &changed));
    QVERIFY(!changed);
}

void TestDocumentAttachments::aNeverPublishedFileIsDeletedOutright()
{
    // A file that has never been published has no revision for its removal
    // to be recorded in, so marking it would mark it forever.
    Stack         s(database(), officeContext());
    PublishedPage page;
    QVERIFY(makePublishedCollectionPage(s, QStringLiteral("Circulars"),
                                        QStringLiteral("Circular 01"), &page));

    QString attachmentId;
    QVERIFY(s.attachments.add(page.pageId, QStringLiteral("Wrong_file.pdf"), QString(),
                              fileOf(QStringLiteral("oops")), QString(), &attachmentId));

    QVERIFY(s.attachmentRemovals.setRemovePending(attachmentId, true));
    QVERIFY2(s.attachmentRemovals.deletedOutright(), "there was nothing published to wait for");

    QList<DocumentAttachment> attachments;
    QVERIFY(s.attachments.listForPage(page.pageId, &attachments));
    QVERIFY(attachments.isEmpty());

    // Soft-deleted, not destroyed (CLAUDE.md §6.4).
    QCOMPARE(rowCountOf(s.db, QStringLiteral("document_attachment")), 1);
}

void TestDocumentAttachments::anOldRevisionKeepsTheVersionItWasPublishedWith()
{
    // §3: "the old revision's history shows v1 after v2 is published".
    Stack         s(database(), officeContext());
    PublishedPage page;
    QVERIFY(makePublishedCollectionPage(s, QStringLiteral("Circulars"),
                                        QStringLiteral("Circular 01"), &page));

    QString attachmentId;
    QVERIFY(s.attachments.add(page.pageId, QStringLiteral("Form.docx"), QString(),
                              fileOf(QStringLiteral("THE FIRST FORM")), QString(),
                              &attachmentId));
    QVERIFY(s.publisher.publishPage(page.pageId, QString(), anyControl(s)));

    QVERIFY(s.attachments.addVersion(attachmentId, QStringLiteral("Form.docx"),
                                     fileOf(QStringLiteral("THE SECOND FORM")), QString(),
                                     QString(), nullptr));
    QVERIFY(s.publisher.publishPage(page.pageId, QString(), anyControl(s)));

    QList<DocumentHistoryReader::PageHistoryEntry> history;
    QVERIFY(s.history.listPageHistory(page.pageId, &history));
    QCOMPARE(history.size(), 3);

    // The newest revision holds v2; the one before it still holds v1, with
    // the bytes it was published with.
    QList<DocumentAttachmentSets::PublishedAttachment> newest;
    QList<DocumentAttachmentSets::PublishedAttachment> before;
    QVERIFY(s.sets.listForRevision(history.at(0).revision.id, &newest));
    QVERIFY(s.sets.listForRevision(history.at(1).revision.id, &before));
    QCOMPARE(newest.first().sequence, 2);
    QCOMPARE(before.first().sequence, 1);

    QByteArray bytes;
    QVERIFY(s.versions.data(before.first().versionId, &bytes));
    QVERIFY2(bytes.startsWith("THE FIRST FORM"), bytes.left(20).constData());
    QVERIFY(s.versions.data(newest.first().versionId, &bytes));
    QVERIFY(bytes.startsWith("THE SECOND FORM"));

    // §1.2's Compare line: "Form.docx v1 → v2".
    QList<DocumentAttachmentSets::Change> changes;
    QVERIFY(s.sets.changesBetween(history.at(1).revision.id, history.at(0).revision.id,
                                  &changes));
    QCOMPARE(changes.size(), 1);
    QCOMPARE(changes.first().name, QStringLiteral("Form.docx"));
    QCOMPARE(changes.first().fromSequence, 1);
    QCOMPARE(changes.first().toSequence, 2);
}

QTEST_MAIN(TestDocumentAttachments)
#include "tst_DocumentAttachments.moc"
