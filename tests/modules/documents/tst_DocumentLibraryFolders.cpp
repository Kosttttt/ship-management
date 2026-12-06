#include "DocumentHistoryTestSupport.h"

#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;

// **Folders and the documents in them** (document-library-spec.md §6):
// nested folders, moving them, the move that must be refused, deleting only
// an empty one, and a Company folder refused on a vessel.
//
// In the repository, with no widget in sight: §4 says permission is enforced
// here, and a screen that greys a menu item is a courtesy on top of a rule
// that holds whether or not it is asked (CLAUDE.md §3).
class TestDocumentLibraryFolders : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void foldersNestAndListWithTheirParents();
    void aFolderMovesToAnotherParentAndToTheTop();
    void aFolderCannotMoveUnderItselfOrItsOwnChild();
    void aFolderIsDeletedOnlyWhenItIsEmptyAndSaysWhyNot();
    void aCompanyFolderIsRefusedOnAVessel();

    void eachKindOfDocumentIsCreatedInAFolder();
    void aDocumentMovesBetweenFolders();
    void twoDocumentsKeepSeparateRevisionNumbering();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    QString m_connectionName;
    QString m_vesselId;
};

void TestDocumentLibraryFolders::init()
{
    m_connectionName = QStringLiteral("docfolders_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));

    QSqlDatabase db = database();
    m_vesselId      = seedVessel(db, QStringLiteral("v1"), QStringLiteral("V UNO"),
                                 QStringLiteral("9074729"));
    QVERIFY(!m_vesselId.isEmpty());
}

void TestDocumentLibraryFolders::cleanup()
{
    closeDatabase(m_connectionName);
}

void TestDocumentLibraryFolders::foldersNestAndListWithTheirParents()
{
    Stack s(database(), officeContext());

    QString sms;
    QString office;
    QString deck;
    QVERIFY2(s.folders.create(QString(), QString(), QStringLiteral("SMS"), &sms),
             qPrintable(s.folders.errorString()));
    QVERIFY(s.folders.create(QString(), sms, QStringLiteral("Office"), &office));
    QVERIFY(s.folders.create(QString(), office, QStringLiteral("Deck"), &deck));

    QList<DocumentFolder> listed;
    QVERIFY(s.folders.list(QString(), &listed));
    QCOMPARE(listed.size(), 3);

    // One query for the whole library, with each folder carrying its parent
    // — which is what the screen builds its tree from (§3).
    QHash<QString, QString> parentOf;
    for (const DocumentFolder& folder : listed) {
        parentOf.insert(folder.id, folder.parentId);
    }
    QVERIFY(parentOf.value(sms).isEmpty());
    QCOMPARE(parentOf.value(office), sms);
    QCOMPARE(parentOf.value(deck), office);

    std::optional<DocumentFolder> top;
    QVERIFY(s.folders.findById(sms, &top));
    QVERIFY(top.has_value());
    QVERIFY(top->isCompanyLibrary());
    QVERIFY(top->isAtTopLevel());
}

void TestDocumentLibraryFolders::aFolderMovesToAnotherParentAndToTheTop()
{
    Stack s(database(), officeContext());

    QString first;
    QString second;
    QString moving;
    QVERIFY(s.folders.create(QString(), QString(), QStringLiteral("SMS"), &first));
    QVERIFY(s.folders.create(QString(), QString(), QStringLiteral("Drawings"), &second));
    QVERIFY(s.folders.create(QString(), first, QStringLiteral("Deck"), &moving));

    QVERIFY2(s.folderMoves.moveTo(moving, second), qPrintable(s.folderMoves.errorString()));

    std::optional<DocumentFolder> moved;
    QVERIFY(s.folders.findById(moving, &moved));
    QCOMPARE(moved->parentId, second);

    // An empty parent is the top of the library, which is a real destination
    // and not "nowhere" (§5's Move to… offers it).
    QVERIFY(s.folderMoves.moveTo(moving, QString()));
    QVERIFY(s.folders.findById(moving, &moved));
    QVERIFY(moved->isAtTopLevel());
}

void TestDocumentLibraryFolders::aFolderCannotMoveUnderItselfOrItsOwnChild()
{
    Stack s(database(), officeContext());

    QString parent;
    QString child;
    QString grandchild;
    QVERIFY(s.folders.create(QString(), QString(), QStringLiteral("SMS"), &parent));
    QVERIFY(s.folders.create(QString(), parent, QStringLiteral("Office"), &child));
    QVERIFY(s.folders.create(QString(), child, QStringLiteral("Deck"), &grandchild));

    // Either of these would cut the branch off the tree: the folder and
    // everything under it would still be rows, and nothing would ever list
    // them again.
    QVERIFY(!s.folderMoves.moveTo(parent, parent));
    QVERIFY(!s.folderMoves.moveTo(parent, child));
    QVERIFY2(!s.folderMoves.moveTo(parent, grandchild),
             "a folder must not move under its own descendant");
    QVERIFY2(s.folderMoves.errorString().contains(QStringLiteral("own")),
             qPrintable(s.folderMoves.errorString()));

    // And the row is untouched, not merely the call refused.
    std::optional<DocumentFolder> reread;
    QVERIFY(s.folders.findById(parent, &reread));
    QVERIFY(reread->isAtTopLevel());
}

void TestDocumentLibraryFolders::aFolderIsDeletedOnlyWhenItIsEmptyAndSaysWhyNot()
{
    Stack s(database(), officeContext());

    QString folder;
    QString subFolder;
    QVERIFY(s.folders.create(QString(), QString(), QStringLiteral("SMS"), &folder));
    QVERIFY(s.folders.create(QString(), folder, QStringLiteral("Office"), &subFolder));

    bool    empty = true;
    QString whyNot;
    QVERIFY(s.folderRemovals.isEmpty(folder, &empty, &whyNot));
    QVERIFY(!empty);
    QVERIFY2(!whyNot.isEmpty(), "§5 asks for a reason, not a silent refusal");
    QVERIFY(!s.folderRemovals.softDelete(folder));

    // A document in it counts as well, which is the case a "children only"
    // check would have got wrong.
    QVERIFY(s.folderRemovals.softDelete(subFolder));
    QString document;
    QVERIFY(s.spaceWrites.create(QString(), folder, QStringLiteral("Deck Manual"),
                                 SpaceKind::Manual, QString(), &document));
    QVERIFY(s.folderRemovals.isEmpty(folder, &empty, &whyNot));
    QVERIFY(!empty);
    QVERIFY(!s.folderRemovals.softDelete(folder));

    // Empty at last — and soft-deleted, like everything else in this
    // project (CLAUDE.md §6.4).
    QVERIFY(s.spaceWrites.softDelete(document));
    QVERIFY2(s.folderRemovals.softDelete(folder), qPrintable(s.folderRemovals.errorString()));

    QList<DocumentFolder> listed;
    QVERIFY(s.folders.list(QString(), &listed));
    QVERIFY(listed.isEmpty());
    QSqlDatabase db = database();
    QCOMPARE(rowCountOf(db, QStringLiteral("document_folder")), 2);
}

void TestDocumentLibraryFolders::aCompanyFolderIsRefusedOnAVessel()
{
    QSqlDatabase db = database();

    const InstallationContext context = vesselContext(m_vesselId, QStringLiteral("9074729"));
    Stack                     onBoard(db, context);

    QVERIFY(!onBoard.folders.create(QString(), QString(), QStringLiteral("Invented"), nullptr));
    QVERIFY2(onBoard.folders.errorString().contains(QStringLiteral("office")),
             qPrintable(onBoard.folders.errorString()));
    QCOMPARE(rowCountOf(db, QStringLiteral("document_folder")), 0);

    // Its own library is entirely the ship's, which is the other half of §4.
    QVERIFY2(onBoard.folders.create(m_vesselId, QString(), QStringLiteral("Port papers"),
                                    nullptr),
             qPrintable(onBoard.folders.errorString()));

    // And a folder of the Company library cannot be changed from on board
    // either, not only created.
    Stack office(db, officeContext());
    QString companyFolder;
    QVERIFY(office.folders.create(QString(), QString(), QStringLiteral("SMS"),
                                  &companyFolder));
    QVERIFY(!onBoard.folders.rename(companyFolder, QStringLiteral("Renamed On Board")));
    QVERIFY(!onBoard.folderRemovals.softDelete(companyFolder));
}

void TestDocumentLibraryFolders::eachKindOfDocumentIsCreatedInAFolder()
{
    Stack s(database(), officeContext());

    QString folder;
    QVERIFY(s.folders.create(QString(), QString(), QStringLiteral("SMS"), &folder));

    // §2's three kinds, all three in a folder of the Company library.
    const QList<QPair<QString, SpaceKind>> wanted = {
        {QStringLiteral("Deck Manual"), SpaceKind::Manual},
        {QStringLiteral("Circulars"), SpaceKind::Collection},
        {QStringLiteral("General Arrangement"), SpaceKind::File},
    };

    for (const QPair<QString, SpaceKind>& one : wanted) {
        QString id;
        QVERIFY2(s.spaceWrites.create(QString(), folder, one.first, one.second, QString(), &id),
                 qPrintable(s.spaceWrites.errorString()));

        std::optional<DocumentSpace> made;
        QVERIFY(s.spaces.findById(id, &made));
        QCOMPARE(made->kind, one.second);
        QCOMPARE(made->folderId, folder);
    }

    QList<DocumentSpace> listed;
    QVERIFY(s.spaces.listIn(QString(), &listed));
    QCOMPARE(listed.size(), 3);

    // A File document has no pages and the other two do, which is what the
    // screen switches on (§5).
    for (const DocumentSpace& document : listed) {
        QCOMPARE(document.hasPages(), !document.isFile());
    }
}

void TestDocumentLibraryFolders::aDocumentMovesBetweenFolders()
{
    Stack s(database(), officeContext());

    QString from;
    QString to;
    QVERIFY(s.folders.create(QString(), QString(), QStringLiteral("SMS"), &from));
    QVERIFY(s.folders.create(QString(), QString(), QStringLiteral("Drawings"), &to));

    QString document;
    QVERIFY(s.spaceWrites.create(QString(), from, QStringLiteral("Deck Manual"),
                                 SpaceKind::Manual, QString(), &document));

    QVERIFY2(s.spaceWrites.moveToFolder(document, to), qPrintable(s.spaceWrites.errorString()));

    std::optional<DocumentSpace> moved;
    QVERIFY(s.spaces.findById(document, &moved));
    QCOMPARE(moved->folderId, to);

    // And out to the top of the library.
    QVERIFY(s.spaceWrites.moveToFolder(document, QString()));
    QVERIFY(s.spaces.findById(document, &moved));
    QVERIFY(moved->folderId.isEmpty());
}

void TestDocumentLibraryFolders::twoDocumentsKeepSeparateRevisionNumbering()
{
    Stack s(database(), officeContext());

    QString folder;
    QVERIFY(s.folders.create(QString(), QString(), QStringLiteral("SMS"), &folder));

    QString first;
    QString second;
    QVERIFY(s.spaceWrites.create(QString(), folder, QStringLiteral("Deck Manual"),
                                 SpaceKind::Manual, QString(), &first));
    QVERIFY(s.spaceWrites.create(QString(), folder, QStringLiteral("Engine Manual"),
                                 SpaceKind::Manual, QString(), &second));

    QString firstPage;
    QString secondPage;
    QVERIFY(s.pages.create(first, QString(), QStringLiteral("Chapter 1"), &firstPage));
    QVERIFY(s.pages.create(second, QString(), QStringLiteral("Chapter 1"), &secondPage));
    QVERIFY(s.pages.saveDraft(firstPage, QStringLiteral("Chapter 1"),
                              paragraph(QStringLiteral("Deck"))));
    QVERIFY(s.pages.saveDraft(secondPage, QStringLiteral("Chapter 1"),
                              paragraph(QStringLiteral("Engine"))));

    // The Deck Manual reaches Rev 3 while the Engine Manual is still at
    // Rev 1: a revision number belongs to a document, and two manuals in one
    // folder share nothing (§2).
    for (int number = 1; number <= 3; ++number) {
        QVERIFY(s.pages.saveDraft(firstPage, QStringLiteral("Chapter 1"),
                                  paragraph(QStringLiteral("Deck %1").arg(number))));
        QVERIFY2(s.publisher.publishManual(first, QStringLiteral("Issue %1").arg(number),
                                           anyControl(s), nullptr),
                 qPrintable(s.publisher.errorString()));
    }
    QVERIFY(s.publisher.publishManual(second, QStringLiteral("Initial issue"), anyControl(s), nullptr));

    std::optional<DocumentSpaceRevision> firstLatest;
    std::optional<DocumentSpaceRevision> secondLatest;
    QVERIFY(s.revisions.latestSpaceRevision(first, &firstLatest));
    QVERIFY(s.revisions.latestSpaceRevision(second, &secondLatest));
    QVERIFY(firstLatest.has_value());
    QVERIFY(secondLatest.has_value());
    // Three publishes end at Rev 2, one publish at Rev 0 — each document
    // starts its own count at 0 since Rev 0
    // (document-control-register-spec.md §6), which is the point of the case:
    // the two counts are separate.
    QCOMPARE(firstLatest->number, 2);
    QCOMPARE(secondLatest->number, 0);
}

QTEST_MAIN(TestDocumentLibraryFolders)
#include "tst_DocumentLibraryFolders.moc"
