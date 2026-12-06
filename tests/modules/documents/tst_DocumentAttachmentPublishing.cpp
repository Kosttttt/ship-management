#include "DocumentAttachmentTestSupport.h"

#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;
using namespace DocumentAttachmentTestSupport;

// Attachments in a Manual space, in Compare, and in Restore
// (document-attachments-search-spec.md §1.2, §3).
//
// Split from tst_DocumentAttachments, which covers one page's files going
// from draft to published; this is about what the rest of the module makes of
// them — the manual's revision, the comparison, and putting an old set back.
class TestDocumentAttachmentPublishing : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void aPageWhoseOnlyChangeIsAFileIsListedByPublishRevision();
    void suchAPageKeepsItsTextInTheNewRevision();
    void compareListsTheAttachmentChanges();
    void restoreBringsBackTheOldAttachmentSet();
    void restoreMarksAFileTheOldRevisionDidNotHave();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    QString m_connectionName;
};

namespace {

// A Manual space with one published chapter — Rev 1.
struct Manual {
    QString spaceId;
    QString pageId;
};

bool makePublishedManual(Stack& s, Manual* made)
{
    if (!addDocument(s, QStringLiteral("SMS Manual"), SpaceKind::Manual, &made->spaceId)) {
        return false;
    }
    if (!s.pages.create(made->spaceId, QString(), QStringLiteral("Chapter 5"), &made->pageId)) {
        return false;
    }
    if (!s.pages.saveDraft(made->pageId, QStringLiteral("Chapter 5"),
                           paragraph(QStringLiteral("Fire drills are held monthly.")))) {
        return false;
    }
    return s.publisher.publishManual(made->spaceId, QStringLiteral("Initial issue"), anyControl(s), nullptr);
}

} // namespace

void TestDocumentAttachmentPublishing::init()
{
    m_connectionName = QStringLiteral("docattpub_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
}

void TestDocumentAttachmentPublishing::cleanup()
{
    closeDatabase(m_connectionName);
}

void TestDocumentAttachmentPublishing::aPageWhoseOnlyChangeIsAFileIsListedByPublishRevision()
{
    // §1.2: "a page whose only change is an attachment appears in Publish
    // revision… like any changed page".
    Stack  s(database(), officeContext());
    Manual manual;
    QVERIFY2(makePublishedManual(s, &manual), qPrintable(s.publisher.errorString()));

    // Nothing outstanding yet.
    QList<DocumentPublisher::PendingChange> changes;
    QVERIFY(s.publisher.pendingChanges(manual.spaceId, &changes));
    QVERIFY(changes.isEmpty());

    // A form attached, and not a word of the page touched.
    QVERIFY(s.attachments.add(manual.pageId, QStringLiteral("Fire_drill_form.docx"), QString(),
                              fileOf(QStringLiteral("form v1")), QString(), nullptr));

    std::optional<DocumentPage> page;
    QVERIFY(s.pages.findById(manual.pageId, &page));
    QVERIFY2(!page->hasDraft(), "its text is untouched, which is the point of the case");

    QVERIFY(s.publisher.pendingChanges(manual.spaceId, &changes));
    QCOMPARE(changes.size(), 1);
    QCOMPARE(changes.first().pageId, manual.pageId);
    QCOMPARE(changes.first().kind, DocumentPublisher::PendingChange::Kind::Changed);
    // Listed under the title it is published as, since there is no draft
    // title to show.
    QCOMPARE(changes.first().title, QStringLiteral("Chapter 5"));

    int number = 0;
    QVERIFY2(s.publisher.publishManual(manual.spaceId, QStringLiteral("Fire drill form added"),
                                       anyControl(s), &number),
             qPrintable(s.publisher.errorString()));
    // Rev 1, not Rev 2: this manual was created in the test and its first
    // revision is 0 since Rev 0 (document-control-register-spec.md §6).
    QCOMPARE(number, 1);

    // And it got a page revision of its own, carrying the form.
    QList<DocumentHistoryReader::PageHistoryEntry> history;
    QVERIFY(s.history.listPageHistory(manual.pageId, &history));
    QCOMPARE(history.size(), 2);
    QCOMPARE(history.at(0).manualNumber, 1);

    QList<DocumentAttachmentSets::PublishedAttachment> set;
    QVERIFY(s.sets.listForRevision(history.at(0).revision.id, &set));
    QCOMPARE(set.size(), 1);
    QCOMPARE(set.first().name, QStringLiteral("Fire_drill_form.docx"));
}

void TestDocumentAttachmentPublishing::suchAPageKeepsItsTextInTheNewRevision()
{
    // The trap this round had to avoid: the page has no draft, so publishing
    // it must **not** take the empty draft as the new text.
    Stack  s(database(), officeContext());
    Manual manual;
    QVERIFY(makePublishedManual(s, &manual));

    QVERIFY(s.attachments.add(manual.pageId, QStringLiteral("Form.docx"), QString(),
                              fileOf(QStringLiteral("form")), QString(), nullptr));
    QVERIFY(s.publisher.publishManual(manual.spaceId, QStringLiteral("Form added"), anyControl(s), nullptr));

    QList<DocumentHistoryReader::PageHistoryEntry> history;
    QVERIFY(s.history.listPageHistory(manual.pageId, &history));
    QCOMPARE(history.at(0).revision.title, QStringLiteral("Chapter 5"));
    QVERIFY2(history.at(0).revision.content.contains(QStringLiteral("Fire drills are held")),
             qPrintable(history.at(0).revision.content));

    // Which also means search still finds it by its words.
    QList<DocumentSearchQuery::Hit> hits;
    QVERIFY(s.search.run(QStringLiteral("drills monthly"), &hits));
    QCOMPARE(hits.size(), 1);
    QCOMPARE(hits.first().pageId, manual.pageId);
}

void TestDocumentAttachmentPublishing::compareListsTheAttachmentChanges()
{
    // §1.2's line under the legend: "Fire_drill_form.docx v2 → v3 ·
    // Muster_list.pdf added · Old_form.doc removed".
    Stack         s(database(), officeContext());
    PublishedPage page;
    QVERIFY(makePublishedCollectionPage(s, QStringLiteral("Circulars"),
                                        QStringLiteral("Circular 01"), &page));

    QString form;
    QString old;
    QVERIFY(s.attachments.add(page.pageId, QStringLiteral("Fire_drill_form.docx"), QString(),
                              fileOf(QStringLiteral("f1")), QString(), &form));
    QVERIFY(s.attachments.add(page.pageId, QStringLiteral("Old_form.doc"), QString(),
                              fileOf(QStringLiteral("o1")), QString(), &old));
    QVERIFY(s.publisher.publishPage(page.pageId, QString(), anyControl(s)));

    // A new version of one, another file added, the third marked to go.
    QVERIFY(s.attachments.addVersion(form, QStringLiteral("Fire_drill_form.docx"),
                                     fileOf(QStringLiteral("f2")), QString(), QString(),
                                     nullptr));
    QVERIFY(s.attachments.add(page.pageId, QStringLiteral("Muster_list.pdf"), QString(),
                              fileOf(QStringLiteral("m1")), QString(), nullptr));
    QVERIFY(s.attachmentRemovals.setRemovePending(old, true));
    QVERIFY(s.publisher.publishPage(page.pageId, QString(), anyControl(s)));

    QList<DocumentHistoryReader::PageHistoryEntry> history;
    QVERIFY(s.history.listPageHistory(page.pageId, &history));

    QList<DocumentAttachmentSets::Change> changes;
    QVERIFY(s.sets.changesBetween(history.at(1).revision.id, history.at(0).revision.id,
                                  &changes));
    QCOMPARE(changes.size(), 3);

    QHash<QString, DocumentAttachmentSets::Change> byName;
    for (const DocumentAttachmentSets::Change& change : changes) {
        byName.insert(change.name, change);
    }

    QCOMPARE(byName.value(QStringLiteral("Fire_drill_form.docx")).fromSequence, 1);
    QCOMPARE(byName.value(QStringLiteral("Fire_drill_form.docx")).toSequence, 2);
    QCOMPARE(byName.value(QStringLiteral("Muster_list.pdf")).fromSequence, 0); // added
    QCOMPARE(byName.value(QStringLiteral("Muster_list.pdf")).toSequence, 1);
    QCOMPARE(byName.value(QStringLiteral("Old_form.doc")).fromSequence, 1);
    QCOMPARE(byName.value(QStringLiteral("Old_form.doc")).toSequence, 0); // removed

    // Two revisions with the same files say nothing, which is what lets
    // Compare keep quiet about them.
    QVERIFY(s.sets.changesBetween(history.at(0).revision.id, history.at(0).revision.id,
                                  &changes));
    QVERIFY(changes.isEmpty());
}

void TestDocumentAttachmentPublishing::restoreBringsBackTheOldAttachmentSet()
{
    // §1.2: Restore of an old revision restores its attachment set into the
    // draft too — and a version is immutable, so making v1 current again
    // means adding a copy of it as the newest.
    Stack         s(database(), officeContext());
    PublishedPage page;
    QVERIFY(makePublishedCollectionPage(s, QStringLiteral("Circulars"),
                                        QStringLiteral("Circular 01"), &page));

    QString form;
    QVERIFY(s.attachments.add(page.pageId, QStringLiteral("Form.docx"), QString(),
                              fileOf(QStringLiteral("THE FIRST FORM")), QString(), &form));
    QVERIFY(s.publisher.publishPage(page.pageId, QStringLiteral("Form v1"), anyControl(s)));

    QVERIFY(s.attachments.addVersion(form, QStringLiteral("Form.docx"),
                                     fileOf(QStringLiteral("THE SECOND FORM")), QString(),
                                     QString(), nullptr));
    QVERIFY(s.publisher.publishPage(page.pageId, QStringLiteral("Form v2"), anyControl(s)));

    QList<DocumentHistoryReader::PageHistoryEntry> history;
    QVERIFY(s.history.listPageHistory(page.pageId, &history));
    QCOMPARE(history.size(), 3);

    // Restore the revision that had v1.
    QVERIFY2(s.restorer.restoreIntoDraft(history.at(1).revision.id),
             qPrintable(s.restorer.errorString()));

    QList<DocumentAttachment> attachments;
    QVERIFY(s.attachments.listForPage(page.pageId, &attachments));
    QCOMPARE(attachments.size(), 1);
    // v3, and it is a copy of v1.
    QCOMPARE(attachments.first().latest.sequence, 3);
    QCOMPARE(attachments.first().change(), DocumentAttachment::Change::NewVersion);

    QByteArray bytes;
    QVERIFY(s.versions.data(attachments.first().latest.id, &bytes));
    QVERIFY2(bytes.startsWith("THE FIRST FORM"), bytes.left(20).constData());
    QCOMPARE(attachments.first().latest.note, QStringLiteral("Restored v1"));

    // **Nothing was published**: v2 is still what the page is published with
    // (document-history-spec.md §5).
    QCOMPARE(attachments.first().published.sequence, 2);
    QCOMPARE(rowCountOf(s.db, QStringLiteral("document_page_revision")), 3);
}

void TestDocumentAttachmentPublishing::restoreMarksAFileTheOldRevisionDidNotHave()
{
    Stack         s(database(), officeContext());
    PublishedPage page;
    QVERIFY(makePublishedCollectionPage(s, QStringLiteral("Circulars"),
                                        QStringLiteral("Circular 01"), &page));

    // Rev 2 has one form; Rev 3 adds a second.
    QVERIFY(s.attachments.add(page.pageId, QStringLiteral("First.docx"), QString(),
                              fileOf(QStringLiteral("first")), QString(), nullptr));
    QVERIFY(s.publisher.publishPage(page.pageId, QString(), anyControl(s)));
    QVERIFY(s.attachments.add(page.pageId, QStringLiteral("Second.docx"), QString(),
                              fileOf(QStringLiteral("second")), QString(), nullptr));
    QVERIFY(s.publisher.publishPage(page.pageId, QString(), anyControl(s)));

    QList<DocumentHistoryReader::PageHistoryEntry> history;
    QVERIFY(s.history.listPageHistory(page.pageId, &history));

    // Back to the revision with one form: the second is marked to go, and is
    // undoable until the page is published (§1.2).
    QVERIFY(s.restorer.restoreIntoDraft(history.at(1).revision.id));

    QList<DocumentAttachment> attachments;
    QVERIFY(s.attachments.listForPage(page.pageId, &attachments));
    QCOMPARE(attachments.size(), 2);

    for (const DocumentAttachment& attachment : attachments) {
        if (attachment.name == QStringLiteral("Second.docx")) {
            QVERIFY2(attachment.removePending, "the newer form is marked to go");
            QCOMPARE(attachment.change(), DocumentAttachment::Change::Removed);
        } else {
            QVERIFY(!attachment.removePending);
        }
    }

    // Published, and the newest revision holds only the first form again.
    QVERIFY(s.publisher.publishPage(page.pageId, QStringLiteral("Back to one form"), anyControl(s)));
    QVERIFY(s.history.listPageHistory(page.pageId, &history));

    QList<DocumentAttachmentSets::PublishedAttachment> set;
    QVERIFY(s.sets.listForRevision(history.at(0).revision.id, &set));
    QCOMPARE(set.size(), 1);
    QCOMPARE(set.first().name, QStringLiteral("First.docx"));
}

QTEST_MAIN(TestDocumentAttachmentPublishing)
#include "tst_DocumentAttachmentPublishing.moc"
