#include "DocumentHistoryTestSupport.h"

#include "modules/documents/ui/DocumentLibraryTree.h"
#include "modules/documents/ui/DocumentWidgetState.h"

#include <QTemporaryDir>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;

namespace {

// Every label in the tree, flattened, so a case can say what is and is not
// offered without walking folders itself.
QStringList labelsIn(DocumentLibraryTree& tree)
{
    QStringList labels;
    auto* widget = tree.findChild<QTreeWidget*>(QStringLiteral("documentLibraryTree"));
    if (widget == nullptr) {
        return labels;
    }
    for (QTreeWidgetItemIterator it(widget); *it != nullptr; ++it) {
        labels << (*it)->text(0);
    }
    return labels;
}

QTreeWidgetItem* itemFor(DocumentLibraryTree& tree, const QString& nameFragment)
{
    auto* widget = tree.findChild<QTreeWidget*>(QStringLiteral("documentLibraryTree"));
    if (widget == nullptr) {
        return nullptr;
    }
    for (QTreeWidgetItemIterator it(widget); *it != nullptr; ++it) {
        if ((*it)->text(0).contains(nameFragment)) {
            return *it;
        }
    }
    return nullptr;
}

} // namespace

// **Archive** — withdrawn from use, kept as a record
// (document-control-register-spec.md §3.5, §9).
//
// Archiving is not deleting, and the difference is the whole point of the
// feature: a document withdrawn from use has to stay readable, with every
// revision it ever had, because that is what an audit asks for. Soft delete
// is still there for a document created by mistake.
class TestDocumentArchive : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void archivingNeedsAReason();
    void anArchivedDocumentKnowsWhenAndWhy();
    void anArchivedDocumentIsNotPublished();
    void itsRevisionsAreAllStillThere();
    void archivingIsReadOnly();
    void unarchiveBringsItBack();
    void unarchiveKeepsTheReasonAsARecord();

    void theTreeHidesAnArchivedDocument();
    void theTreeShowsItWhenShowArchivedIsTicked();
    void theTreeMarksItArchivedAndGreysIt();
    void showArchivedIsRemembered();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    // A Collection document with one published page, so there is a revision
    // to keep.
    QString publishedDocument(Stack& s, const QString& name);

    QString       m_connectionName;
    QTemporaryDir m_settings;
};

void TestDocumentArchive::initTestCase()
{
    QVERIFY(m_settings.isValid());

    // Never the real settings file (CLAUDE.md §10.1): "Show archived" is
    // remembered, and remembering it in the developer's own installation
    // would be a test changing the program's state.
    DocumentWidgetState::setSettingsFileOverride(
        m_settings.filePath(QStringLiteral("state.ini")));
}

void TestDocumentArchive::init()
{
    m_connectionName = QStringLiteral("archive_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
}

void TestDocumentArchive::cleanup()
{
    closeDatabase(m_connectionName);
}

QString TestDocumentArchive::publishedDocument(Stack& s, const QString& name)
{
    QString documentId;
    if (!addDocument(s, name, SpaceKind::Collection, &documentId)) {
        return QString();
    }
    if (publishThreeTimes(s, documentId, QStringLiteral("Circular 01")).isEmpty()) {
        return QString();
    }
    return documentId;
}

void TestDocumentArchive::archivingNeedsAReason()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Old Manual"), SpaceKind::Manual, &documentId));

    // §3.5: "archived, no reason given" is the line an auditor asks about,
    // so it is better refused than stored.
    QVERIFY2(!s.controlWrites.archive(documentId, QString()),
             "a reason is required");
    QVERIFY(!s.controlWrites.errorString().isEmpty());
    QVERIFY2(!s.controlWrites.archive(documentId, QStringLiteral("   ")),
             "and whitespace is not a reason");

    std::optional<DocumentSpace> document;
    QVERIFY(s.spaces.findById(documentId, &document));
    QVERIFY(document.has_value());
    QVERIFY(!document->isArchived());
}

void TestDocumentArchive::anArchivedDocumentKnowsWhenAndWhy()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Old Manual"), SpaceKind::Manual, &documentId));
    QVERIFY2(s.controlWrites.archive(documentId, QStringLiteral("Replaced by SMS-DM-05")),
             qPrintable(s.controlWrites.errorString()));

    std::optional<DocumentSpace> document;
    QVERIFY(s.spaces.findById(documentId, &document));
    QVERIFY(document.has_value());
    QVERIFY(document->isArchived());
    QCOMPARE(document->archivedReason, QStringLiteral("Replaced by SMS-DM-05"));
    QVERIFY2(document->archivedAtUtc.isValid(),
             "§3.3: Archived is an act somebody performed, so it carries its moment");
}

void TestDocumentArchive::anArchivedDocumentIsNotPublished()
{
    Stack s(database(), officeContext());

    const QString documentId = publishedDocument(s, QStringLiteral("Circulars"));
    QVERIFY(!documentId.isEmpty());

    std::optional<DocumentRegisterReader::Row> before;
    QVERIFY(s.registerReader.rowFor(documentId, QDate::currentDate(), &before));
    QVERIFY(before.has_value());
    QCOMPARE(before->status, DocumentStatus::Published);

    QVERIFY(s.controlWrites.archive(documentId, QStringLiteral("Superseded")));

    // §3.3: Archived wins over Published. A document withdrawn from use is
    // not "in force" merely because it has a revision.
    std::optional<DocumentRegisterReader::Row> after;
    QVERIFY(s.registerReader.rowFor(documentId, QDate::currentDate(), &after));
    QVERIFY(after.has_value());
    QCOMPARE(after->status, DocumentStatus::Archived);

    // The domain says the same thing on its own, which is what the overview
    // asks (§8).
    QCOMPARE(documentStatus(true, true), DocumentStatus::Archived);
    QCOMPARE(documentStatus(false, true), DocumentStatus::Published);
    QCOMPARE(documentStatus(false, false), DocumentStatus::Draft);
    QCOMPARE(documentStatus(true, false), DocumentStatus::Archived);
}

void TestDocumentArchive::itsRevisionsAreAllStillThere()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, &documentId));
    const QString pageId = publishThreeTimes(s, documentId, QStringLiteral("Circular 01"));
    QVERIFY(!pageId.isEmpty());

    QVERIFY(s.controlWrites.archive(documentId, QStringLiteral("Withdrawn")));

    // §3.5: "kept with all its revisions — archiving is not deletion". Three
    // published revisions before, three after, each still readable.
    QList<DocumentHistoryReader::PageHistoryEntry> history;
    QVERIFY(s.history.listPageHistory(pageId, &history));
    QCOMPARE(history.size(), 3);

    std::optional<DocumentPageRevision> oldest;
    QVERIFY(s.history.findPageRevision(history.last().revision.id, &oldest));
    QVERIFY(oldest.has_value());
    QVERIFY(!oldest->content.isEmpty());
}

void TestDocumentArchive::archivingIsReadOnly()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, &documentId));
    QString pageId;
    QVERIFY(s.pages.create(documentId, QString(), QStringLiteral("Circular 01"), &pageId));
    QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("Circular 01"),
                              paragraph(QStringLiteral("First issue"))));
    QVERIFY(s.publisher.publishPage(pageId, QStringLiteral("First issue"), anyControl(s)));

    QVERIFY(s.controlWrites.archive(documentId, QStringLiteral("Withdrawn")));

    // §3.5: read-only, refused in the repository rather than by greying a
    // button — the same reasoning §4 gives for the lists and CLAUDE.md §3
    // for the vessel filter.
    QVERIFY2(!s.pages.saveDraft(pageId, QStringLiteral("Circular 01"),
                                paragraph(QStringLiteral("Edited after archiving"))),
             "an archived document may not be edited");
    QVERIFY2(!s.publisher.publishPage(pageId, QStringLiteral("Another issue"), anyControl(s)),
             "nor published");
    QString newPageId;
    QVERIFY2(!s.pages.create(documentId, QString(), QStringLiteral("Circular 02"), &newPageId),
             "nor added to");
}

void TestDocumentArchive::unarchiveBringsItBack()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, &documentId));
    QString pageId;
    QVERIFY(s.pages.create(documentId, QString(), QStringLiteral("Circular 01"), &pageId));

    QVERIFY(s.controlWrites.archive(documentId, QStringLiteral("Withdrawn by mistake")));
    QVERIFY2(s.controlWrites.unarchive(documentId), qPrintable(s.controlWrites.errorString()));

    std::optional<DocumentSpace> document;
    QVERIFY(s.spaces.findById(documentId, &document));
    QVERIFY(document.has_value());
    QVERIFY(!document->isArchived());

    // And it can be worked on again, which is what "restored" has to mean.
    QVERIFY2(s.pages.saveDraft(pageId, QStringLiteral("Circular 01"),
                               paragraph(QStringLiteral("Back in use"))),
             qPrintable(s.pages.errorString()));
}

void TestDocumentArchive::unarchiveKeepsTheReasonAsARecord()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, &documentId));
    QVERIFY(s.controlWrites.archive(documentId, QStringLiteral("Replaced by SMS-DM-05")));
    QVERIFY(s.controlWrites.unarchive(documentId));

    // §3.5: "It keeps the reason it was archived with, as the record of a
    // document that came back." Clearing it would lose the only trace that
    // the document was ever out of use.
    std::optional<DocumentSpace> document;
    QVERIFY(s.spaces.findById(documentId, &document));
    QVERIFY(document.has_value());
    QCOMPARE(document->archivedReason, QStringLiteral("Replaced by SMS-DM-05"));
    QVERIFY(!document->archivedAtUtc.isValid());
}

void TestDocumentArchive::theTreeHidesAnArchivedDocument()
{
    Stack s(database(), officeContext());

    QString keptId;
    QString archivedId;
    QVERIFY(addDocument(s, QStringLiteral("In Use"), SpaceKind::Manual, &keptId));
    QVERIFY(addDocument(s, QStringLiteral("Withdrawn"), SpaceKind::Manual, &archivedId));
    QVERIFY(s.controlWrites.archive(archivedId, QStringLiteral("Superseded")));

    DocumentLibraryTree tree(s.folders, s.folderMoves, s.folderRemovals, s.spaces,
                             s.spaceWrites, s.standardApplier, s.standardFolders, s.pages,
                             s.moves, s.pageRemovals, s.revisions, s.publisher, s.status,
                             s.filePublisher, s.lookups, s.creation);
    tree.setLibrary(QString());

    // §3.5: hidden unless "Show archived" is ticked. The document in use is
    // there, so an empty tree is not what is being measured.
    QCOMPARE(labelsIn(tree).filter(QStringLiteral("In Use")).size(), 1);
    QCOMPARE(labelsIn(tree).filter(QStringLiteral("Withdrawn")).size(), 0);
}

void TestDocumentArchive::theTreeShowsItWhenShowArchivedIsTicked()
{
    Stack s(database(), officeContext());

    QString archivedId;
    QVERIFY(addDocument(s, QStringLiteral("Withdrawn"), SpaceKind::Manual, &archivedId));
    QVERIFY(s.controlWrites.archive(archivedId, QStringLiteral("Superseded")));

    DocumentLibraryTree tree(s.folders, s.folderMoves, s.folderRemovals, s.spaces,
                             s.spaceWrites, s.standardApplier, s.standardFolders, s.pages,
                             s.moves, s.pageRemovals, s.revisions, s.publisher, s.status,
                             s.filePublisher, s.lookups, s.creation);
    tree.setShowArchived(true);
    tree.setLibrary(QString());

    QVERIFY2(labelsIn(tree).filter(QStringLiteral("Withdrawn")).size() == 1,
             "§3.5: ticked, the archived document is there to be looked at");
}

void TestDocumentArchive::theTreeMarksItArchivedAndGreysIt()
{
    Stack s(database(), officeContext());

    QString archivedId;
    QVERIFY(addDocument(s, QStringLiteral("Withdrawn"), SpaceKind::Manual, &archivedId));
    QVERIFY(s.controlWrites.archive(archivedId, QStringLiteral("Superseded")));

    DocumentLibraryTree tree(s.folders, s.folderMoves, s.folderRemovals, s.spaces,
                             s.spaceWrites, s.standardApplier, s.standardFolders, s.pages,
                             s.moves, s.pageRemovals, s.revisions, s.publisher, s.status,
                             s.filePublisher, s.lookups, s.creation);
    tree.setShowArchived(true);
    tree.setLibrary(QString());

    QTreeWidgetItem* item = itemFor(tree, QStringLiteral("Withdrawn"));
    QVERIFY(item != nullptr);

    // §3.5: "greyed in the tree with an 'Archived' mark". Said in the label
    // as well as in the colour, so a reader who cannot tell one grey from
    // another still knows.
    QVERIFY2(item->text(0).contains(QStringLiteral("Archived")), qPrintable(item->text(0)));
    QVERIFY2(item->font(0).italic(), "and set apart from the documents in use");
    QVERIFY2(!item->font(0).bold(), "a withdrawn document is not emphasised");
}


void TestDocumentArchive::showArchivedIsRemembered()
{
    // §3.5: remembered, like every other choice this screen keeps
    // (DocumentWidgetState). Written to the throwaway settings file this
    // suite set up, never the real one.
    const QString key = QStringLiteral("showArchivedTestKey");
    QVERIFY(!DocumentWidgetState::tickedState(key, false));

    DocumentWidgetState::setTickedState(key, true);
    QVERIFY(DocumentWidgetState::tickedState(key, false));

    DocumentWidgetState::setTickedState(key, false);
    QVERIFY(!DocumentWidgetState::tickedState(key, true));
}

QTEST_MAIN(TestDocumentArchive)
#include "tst_DocumentArchive.moc"
