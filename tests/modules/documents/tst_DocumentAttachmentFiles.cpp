#include "DocumentAttachmentTestSupport.h"

#include "core/DatabaseBackup.h"
#include "modules/documents/service/DocumentAttachmentFiles.h"

#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;
using namespace DocumentAttachmentTestSupport;

// Getting a file out of the database (§1.4), the size rule's own wording
// (§1.3), and whether an attachment survives a backup
// (document-attachments-search-spec.md §3).
//
// **No real file is written outside a QTemporaryDir**, and the folder is
// passed in rather than worked out — the rule CLAUDE.md §10.1 exists for.
class TestDocumentAttachmentFiles : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // §1.4
    void openWritesACopyIntoTheFolderItWasGiven();
    void twoVersionsOfOneFileDoNotOverwriteEachOther();
    void cleanUpEmptiesTheFolder();
    void saveAsWritesWhereverItIsTold();

    // §1.3's wording, without a database
    void theRefusalSaysTheSizeAndWhatToDoInstead();

    // §3's last line
    void anAttachmentSurvivesABackupByteForByte();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    QString m_connectionName;
};

void TestDocumentAttachmentFiles::init()
{
    m_connectionName = QStringLiteral("docattfiles_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
}

void TestDocumentAttachmentFiles::cleanup()
{
    closeDatabase(m_connectionName);
}

void TestDocumentAttachmentFiles::openWritesACopyIntoTheFolderItWasGiven()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());

    DocumentAttachmentFiles files(folder.path());
    const QByteArray        data = fileOf(QStringLiteral("the form itself"), 500);

    QString written;
    QVERIFY2(files.writeTemporaryCopy(QStringLiteral("version-1"),
                                      QStringLiteral("Fire_drill_form.docx"), data, &written),
             qPrintable(files.errorString()));

    // Inside the folder it was given, and nowhere else (§1.4).
    QVERIFY2(written.startsWith(folder.path()), qPrintable(written));
    QVERIFY(QFile::exists(written));
    QVERIFY(written.endsWith(QStringLiteral("Fire_drill_form.docx")));

    // Byte for byte, because the point of a copy is that it is the file.
    QFile copy(written);
    QVERIFY(copy.open(QIODevice::ReadOnly));
    QCOMPARE(copy.readAll(), data);
    copy.close();

    // And the user is told it is a copy — the one thing that stops an edit
    // being lost silently.
    QVERIFY(DocumentAttachmentFiles::openedCopyNotice().contains(
        QStringLiteral("Upload new version")));
}

void TestDocumentAttachmentFiles::twoVersionsOfOneFileDoNotOverwriteEachOther()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    DocumentAttachmentFiles files(folder.path());

    QString first;
    QString second;
    QVERIFY(files.writeTemporaryCopy(QStringLiteral("version-1"), QStringLiteral("Form.docx"),
                                     fileOf(QStringLiteral("ONE")), &first));
    QVERIFY(files.writeTemporaryCopy(QStringLiteral("version-2"), QStringLiteral("Form.docx"),
                                     fileOf(QStringLiteral("TWO")), &second));

    QVERIFY(first != second);

    QFile one(first);
    QFile two(second);
    QVERIFY(one.open(QIODevice::ReadOnly));
    QVERIFY(two.open(QIODevice::ReadOnly));
    QVERIFY(one.readAll().startsWith("ONE"));
    QVERIFY(two.readAll().startsWith("TWO"));
}

void TestDocumentAttachmentFiles::cleanUpEmptiesTheFolder()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    DocumentAttachmentFiles files(folder.path());

    QString written;
    QVERIFY(files.writeTemporaryCopy(QStringLiteral("version-1"), QStringLiteral("A.docx"),
                                     fileOf(QStringLiteral("a")), &written));
    QVERIFY(files.writeTemporaryCopy(QStringLiteral("version-2"), QStringLiteral("B.pdf"),
                                     fileOf(QStringLiteral("b")), nullptr));

    int removed = 0;
    QVERIFY2(files.cleanUp(&removed), qPrintable(files.errorString()));
    QCOMPARE(removed, 2);
    QVERIFY(!QFile::exists(written));

    // The folder itself stays — it is the program's, and the next Open wants
    // it there.
    QVERIFY(QDir(folder.path()).exists());
    QVERIFY(QDir(folder.path())
                .entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)
                .isEmpty());

    // Cleaning an empty folder, or one that was never made, is not a
    // failure: it runs at every start.
    QVERIFY(files.cleanUp(&removed));
    QCOMPARE(removed, 0);
    DocumentAttachmentFiles never(folder.filePath(QStringLiteral("not-there")));
    QVERIFY(never.cleanUp(&removed));
    QCOMPARE(removed, 0);
}

void TestDocumentAttachmentFiles::saveAsWritesWhereverItIsTold()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    DocumentAttachmentFiles files(folder.path());

    // Save as… is the one case that writes outside the program's own folder,
    // because the user picked the place (§1.4).
    QTemporaryDir elsewhere;
    QVERIFY(elsewhere.isValid());
    const QString target = elsewhere.filePath(QStringLiteral("Saved form.docx"));
    const QByteArray data = fileOf(QStringLiteral("saved"), 300);

    QVERIFY2(files.saveAs(target, data), qPrintable(files.errorString()));

    QFile saved(target);
    QVERIFY(saved.open(QIODevice::ReadOnly));
    QCOMPARE(saved.readAll(), data);
    saved.close();

    // A place that does not exist is reported, not created somewhere else.
    QVERIFY(!files.saveAs(elsewhere.filePath(QStringLiteral("no/such/folder/x.docx")), data));
    QVERIFY(!files.errorString().isEmpty());
}

void TestDocumentAttachmentFiles::theRefusalSaysTheSizeAndWhatToDoInstead()
{
    // The rule and its words are in the domain, so they can be checked
    // without a database or a screen (§1.3).
    QVERIFY(DocumentAttachmentLimits::refusalFor(1, QStringLiteral("a.docx")).isEmpty());
    QVERIFY(DocumentAttachmentLimits::refusalFor(DocumentAttachmentLimits::kMaxBytes,
                                                 QStringLiteral("a.docx"))
                .isEmpty());

    const QString empty = DocumentAttachmentLimits::refusalFor(0, QStringLiteral("Empty.docx"));
    QVERIFY(empty.contains(QStringLiteral("Empty.docx")));
    QVERIFY(empty.contains(QStringLiteral("empty")));

    // §1.3's example: a 41 MB file says 41 MB, says the limit, and says what
    // to do with a big drawing instead.
    const qint64  fortyOne = 41LL * 1024 * 1024;
    const QString tooBig =
        DocumentAttachmentLimits::refusalFor(fortyOne, QStringLiteral("Drawing.pdf"));
    QVERIFY2(tooBig.contains(QStringLiteral("41.0 MB")), qPrintable(tooBig));
    QVERIFY(tooBig.contains(QStringLiteral("25.0 MB")));
    QVERIFY(tooBig.contains(QStringLiteral("kept outside the program")));

    QCOMPARE(DocumentAttachmentLimits::formatSize(512), QStringLiteral("512 bytes"));
    QCOMPARE(DocumentAttachmentLimits::formatSize(2048), QStringLiteral("2 KB"));
    QCOMPARE(DocumentAttachmentLimits::formatSize(1536 * 1024), QStringLiteral("1.5 MB"));
}

void TestDocumentAttachmentFiles::anAttachmentSurvivesABackupByteForByte()
{
    // §3's last line. This is the reason the files are in the database at
    // all: a backup is one file, and it has the forms in it.
    QTemporaryDir folder;
    QVERIFY(folder.isValid());

    // Bytes that are not text and not all the same, so a truncation or a
    // text conversion anywhere along the way would show.
    QByteArray original;
    for (int index = 0; index < 50000; ++index) {
        original.append(static_cast<char>((index * 7) % 256));
    }

    QString versionId;
    {
        Stack         s(database(), officeContext());
        PublishedPage page;
        QVERIFY(makePublishedCollectionPage(s, QStringLiteral("Circulars"),
                                            QStringLiteral("Circular 01"), &page));

        QString attachmentId;
        QVERIFY2(s.attachments.add(page.pageId, QStringLiteral("Drawing.pdf"),
                                   QStringLiteral("General arrangement"), original,
                                   QStringLiteral("application/pdf"), &attachmentId),
                 qPrintable(s.attachments.errorString()));
        QVERIFY(s.publisher.publishPage(page.pageId, QString(), anyControl(s)));

        QList<DocumentAttachment> attachments;
        QVERIFY(s.attachments.listForPage(page.pageId, &attachments));
        versionId = attachments.first().latest.id;

        // The program's own backup, through its own connection — not a file
        // copy (database-backup-spec §2).
        QString error;
        QVERIFY2(DatabaseBackup::writeTo(s.db, folder.filePath(QStringLiteral("backup.db")),
                                         &error),
                 qPrintable(error));
    }

    QVERIFY(QFile::exists(folder.filePath(QStringLiteral("backup.db"))));

    // Restoring is opening that file, which is what RestoreSwap arranges for
    // on the next start. The attachment has to come back as itself.
    const QString restoredConnection = QStringLiteral("docattfiles_restored");
    {
        QSqlDatabase restored =
            QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), restoredConnection);
        restored.setDatabaseName(folder.filePath(QStringLiteral("backup.db")));
        QVERIFY(restored.open());

        DocumentAttachmentVersions versions(restored, QStringLiteral("OFFICE"));
        QByteArray                 fromBackup;
        QVERIFY2(versions.data(versionId, &fromBackup), qPrintable(versions.errorString()));

        QCOMPARE(fromBackup.size(), original.size());
        QVERIFY2(fromBackup == original, "the file came back changed");

        // And its description and size came with it.
        std::optional<DocumentAttachmentVersion> version;
        QVERIFY(versions.find(versionId, &version));
        QVERIFY(version.has_value());
        QCOMPARE(version->sizeBytes, static_cast<qint64>(original.size()));
        QCOMPARE(version->originalFileName, QStringLiteral("Drawing.pdf"));
    }
    closeDatabase(restoredConnection);
}

QTEST_MAIN(TestDocumentAttachmentFiles)
#include "tst_DocumentAttachmentFiles.moc"
