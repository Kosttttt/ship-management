#include "DocumentHistoryTestSupport.h"

#include "modules/documents/domain/DocumentAttachment.h"
#include "modules/documents/service/DocumentAttachmentFiles.h"

#include <QTemporaryDir>
#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;

// **File documents** (document-library-spec.md §2, §6): a document that *is*
// a file — a drawing, a form, an approved plan — rather than a tree of pages.
//
// How a version is stored was the other question this round had to answer:
// `document_file_version`, which is the attachment-version table's twin, with
// the published revision read back through `document_space_revision`'s new
// `file_version_id` rather than written on the version row. So "which version
// is current" has exactly one answer — the one the document's latest revision
// names — and there is no second copy of it to go stale (CLAUDE.md §6.7).
//
// The two-step shape is the point: uploading does not change what anybody
// reads. An approved plan that changed the moment somebody dropped a file on
// it would be a controlled document that nobody controls.
class TestDocumentFileDocuments : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void anUploadedVersionIsPendingUntilItIsPublished();
    void publishingGivesTheVersionTheDocumentsNextRevisionNumber();
    void olderVersionsAreKeptAndListedWithTheirRevisions();
    void publishingIsRefusedWhenNothingIsPending();
    void theSizeLimitIsRefusedBeforeAnythingIsStored();
    void openAndSaveAsHandOutTheStoredBytes();
    void aReadOnlyLibraryRefusesUploadAndPublish();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    // A File document at the top of the Company library.
    QString makeFileDocument(Stack& s, const QString& name);

    QString m_connectionName;
    QString m_vesselId;
};

void TestDocumentFileDocuments::init()
{
    m_connectionName = QStringLiteral("docfiles_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));

    QSqlDatabase db = database();
    m_vesselId      = seedVessel(db, QStringLiteral("v1"), QStringLiteral("V UNO"),
                                 QStringLiteral("9074729"));
    QVERIFY(!m_vesselId.isEmpty());
}

void TestDocumentFileDocuments::cleanup()
{
    closeDatabase(m_connectionName);
}

QString TestDocumentFileDocuments::makeFileDocument(Stack& s, const QString& name)
{
    QString id;
    if (!s.spaceWrites.create(QString(), QString(), name, SpaceKind::File, QString(), &id)) {
        return QString();
    }
    return id;
}

void TestDocumentFileDocuments::anUploadedVersionIsPendingUntilItIsPublished()
{
    Stack         s(database(), officeContext());
    const QString document = makeFileDocument(s, QStringLiteral("General Arrangement"));
    QVERIFY(!document.isEmpty());

    // A File document starts with nothing in it, exactly as a page with no
    // revision does.
    DocumentFileState state;
    QVERIFY2(s.filePublisher.stateOf(document, &state), qPrintable(s.filePublisher.errorString()));
    QVERIFY(!state.current.has_value());
    QVERIFY(!state.hasUnpublishedChanges());

    QVERIFY2(s.filePublisher.upload(document, QStringLiteral("GA-1042.pdf"), QByteArray("v1"),
                                    QStringLiteral("application/pdf"), QString(), QString(),
                                    nullptr),
             qPrintable(s.filePublisher.errorString()));

    QVERIFY(s.filePublisher.stateOf(document, &state));
    QVERIFY2(!state.current.has_value(), "an upload must not become current on its own");
    QCOMPARE(state.pending.size(), 1);
    QVERIFY(state.hasUnpublishedChanges());

    // Which is also the tree's marker — the same question
    // DocumentPageStatus answers for a page (documents-layout-spec.md §1).
    bool changed = false;
    QVERIFY(s.filePublisher.hasUnpublishedChanges(document, &changed));
    QVERIFY(changed);

    QVERIFY(s.filePublisher.publish(document, QStringLiteral("Approved"), anyControl(s), nullptr));

    QVERIFY(s.filePublisher.stateOf(document, &state));
    QVERIFY(state.current.has_value());
    QCOMPARE(state.current->originalFileName, QStringLiteral("GA-1042.pdf"));
    QVERIFY(state.pending.isEmpty());
    QVERIFY(!state.hasUnpublishedChanges());
}

void TestDocumentFileDocuments::publishingGivesTheVersionTheDocumentsNextRevisionNumber()
{
    Stack         s(database(), officeContext());
    const QString document = makeFileDocument(s, QStringLiteral("General Arrangement"));
    QVERIFY(!document.isEmpty());

    // Rev 0, Rev 1, Rev 2: a document created from this step on numbers its
    // first issue 0 (document-control-register-spec.md §6). The label still
    // reads "Rev N" of the sequence the yard gave the drawing, which is a
    // different thing from this document's own revision number.
    for (int expected = 0; expected <= 2; ++expected) {
        QVERIFY(s.filePublisher.upload(
            document, QStringLiteral("GA-1042.pdf"), QByteArray("bytes"),
            QStringLiteral("application/pdf"),
            QStringLiteral("Rev %1 — approved DNV").arg(expected),
            QStringLiteral("Frames 12–18 redrawn"), nullptr));

        int published = 0;
        QVERIFY2(s.filePublisher.publish(document, QStringLiteral("Issue %1").arg(expected),
                                         anyControl(s), &published),
                 qPrintable(s.filePublisher.errorString()));
        QCOMPARE(published, expected);
    }

    // The document's own Rev N, in `document_space_revision` — the same
    // table a Manual's whole-manual revisions go in, which is what §3 asked
    // for rather than a second mechanism.
    std::optional<DocumentSpaceRevision> latest;
    QVERIFY(s.revisions.latestSpaceRevision(document, &latest));
    QVERIFY(latest.has_value());
    QCOMPARE(latest->number, 2);
    QCOMPARE(latest->note, QStringLiteral("Issue 2"));

    DocumentFileState state;
    QVERIFY(s.filePublisher.stateOf(document, &state));
    QVERIFY(state.current.has_value());
    QCOMPARE(state.current->sequence, 3);
    QVERIFY(state.current->isPublished());
    QCOMPARE(*state.current->publishedAs, 2);

    // The office's label, which is free text because what a class society
    // writes on an approved plan is not this program's to format (§2).
    QCOMPARE(state.current->label, QStringLiteral("Rev 2 — approved DNV"));
    QCOMPARE(state.current->note, QStringLiteral("Frames 12–18 redrawn"));
}

void TestDocumentFileDocuments::olderVersionsAreKeptAndListedWithTheirRevisions()
{
    Stack         s(database(), officeContext());
    const QString document = makeFileDocument(s, QStringLiteral("Mooring plan"));
    QVERIFY(!document.isEmpty());

    QVERIFY(s.filePublisher.upload(document, QStringLiteral("moor-v1.pdf"), QByteArray("one"),
                                   QStringLiteral("application/pdf"), QString(), QString(),
                                   nullptr));
    QVERIFY(s.filePublisher.publish(document, QStringLiteral("Initial issue"), anyControl(s), nullptr));
    QVERIFY(s.filePublisher.upload(document, QStringLiteral("moor-v2.pdf"), QByteArray("two"),
                                   QStringLiteral("application/pdf"), QString(), QString(),
                                   nullptr));
    QVERIFY(s.filePublisher.publish(document, QStringLiteral("Winch moved"), anyControl(s), nullptr));

    // A third, uploaded and left pending — which is what the office sees
    // while it waits for approval.
    QVERIFY(s.filePublisher.upload(document, QStringLiteral("moor-v3.pdf"),
                                   QByteArray("three"), QStringLiteral("application/pdf"),
                                   QString(), QString(), nullptr));

    QList<DocumentFileVersion> versions;
    QVERIFY(s.filePublisher.versionsOf(document, &versions));
    QCOMPARE(versions.size(), 3);

    // Newest first, so "the latest" is the first one rather than a search.
    QCOMPARE(versions.at(0).sequence, 3);
    QVERIFY(!versions.at(0).isPublished());
    // The upload sequence still counts from 1 — it is how many files have
    // been uploaded, not a revision number. The **revision** each was
    // published as counts from 0 since Rev 0 (§6).
    QCOMPARE(versions.at(1).sequence, 2);
    QCOMPARE(*versions.at(1).publishedAs, 1);
    QCOMPARE(versions.at(2).sequence, 1);
    QCOMPARE(*versions.at(2).publishedAs, 0);

    // **The first issue still hands out the file it was approved with**, which is
    // the whole reason versions are immutable.
    QByteArray data;
    QVERIFY(s.fileVersions.data(versions.at(2).id, &data));
    QCOMPARE(data, QByteArray("one"));
}

void TestDocumentFileDocuments::publishingIsRefusedWhenNothingIsPending()
{
    Stack         s(database(), officeContext());
    const QString document = makeFileDocument(s, QStringLiteral("General Arrangement"));
    QVERIFY(!document.isEmpty());

    // Nothing uploaded at all.
    QVERIFY(!s.filePublisher.publish(document, QString(), anyControl(s), nullptr));

    QVERIFY(s.filePublisher.upload(document, QStringLiteral("GA.pdf"), QByteArray("v1"),
                                   QStringLiteral("application/pdf"), QString(), QString(),
                                   nullptr));
    QVERIFY(s.filePublisher.publish(document, QStringLiteral("Initial issue"), anyControl(s), nullptr));

    // And nothing new since: a revision that changed nothing is a line in
    // the Record of Revisions that means nothing.
    QVERIFY(!s.filePublisher.publish(document, QStringLiteral("Again"), anyControl(s), nullptr));

    std::optional<DocumentSpaceRevision> latest;
    QVERIFY(s.revisions.latestSpaceRevision(document, &latest));
    // The first issue is Rev 0 since §6.
    QCOMPARE(latest->number, 0);
}

void TestDocumentFileDocuments::theSizeLimitIsRefusedBeforeAnythingIsStored()
{
    Stack         s(database(), officeContext());
    const QString document = makeFileDocument(s, QStringLiteral("General Arrangement"));
    QVERIFY(!document.isEmpty());

    // §2 shares the 25 MB rule with attachments rather than inventing a
    // second one, so the refusal is in the same words.
    const QByteArray tooBig(DocumentAttachmentLimits::kMaxBytes + 1, 'x');
    QVERIFY(!s.filePublisher.upload(document, QStringLiteral("huge.pdf"), tooBig,
                                    QStringLiteral("application/pdf"), QString(), QString(),
                                    nullptr));
    QVERIFY2(!s.filePublisher.errorString().isEmpty(),
             "a refusal must say why, not fail silently");

    // Nothing was written: the limit is checked before the row, not after.
    QSqlDatabase db = database();
    QCOMPARE(rowCountOf(db, QStringLiteral("document_file_version")), 0);

    DocumentFileState state;
    QVERIFY(s.filePublisher.stateOf(document, &state));
    QVERIFY(!state.hasUnpublishedChanges());
}

void TestDocumentFileDocuments::openAndSaveAsHandOutTheStoredBytes()
{
    Stack         s(database(), officeContext());
    const QString document = makeFileDocument(s, QStringLiteral("Mooring plan"));
    QVERIFY(!document.isEmpty());

    QVERIFY(s.filePublisher.upload(document, QStringLiteral("moor.pdf"),
                                   QByteArray("the drawing"),
                                   QStringLiteral("application/pdf"), QString(), QString(),
                                   nullptr));
    QVERIFY(s.filePublisher.publish(document, QStringLiteral("Initial issue"), anyControl(s), nullptr));

    DocumentFileState state;
    QVERIFY(s.filePublisher.stateOf(document, &state));
    QVERIFY(state.latest().has_value());

    // The file service is the attachments' own, shared rather than copied
    // (§3), and the folder is **passed in, never guessed** — a QTemporaryDir
    // here and only main()'s real one in the program (CLAUDE.md §10.1).
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    DocumentAttachmentFiles files(folder.path());

    QByteArray data;
    QVERIFY(s.fileVersions.data(state.latest()->id, &data));
    QCOMPARE(data, QByteArray("the drawing"));

    // Open writes a copy, because there is no file to open in place.
    QString written;
    QVERIFY2(files.writeTemporaryCopy(state.latest()->id, state.latest()->originalFileName,
                                      data, &written),
             qPrintable(files.errorString()));
    QVERIFY(QFile::exists(written));
    QVERIFY(written.startsWith(folder.path()));

    // Save as… goes wherever the user picked, which is the one case that
    // writes outside that folder.
    const QString target = folder.filePath(QStringLiteral("saved-elsewhere.pdf"));
    QVERIFY(files.saveAs(target, data));
    QFile saved(target);
    QVERIFY(saved.open(QIODevice::ReadOnly));
    QCOMPARE(saved.readAll(), QByteArray("the drawing"));
}

void TestDocumentFileDocuments::aReadOnlyLibraryRefusesUploadAndPublish()
{
    QSqlDatabase db = database();

    Stack         office(db, officeContext());
    const QString company = makeFileDocument(office, QStringLiteral("General Arrangement"));
    QVERIFY(!company.isEmpty());
    QVERIFY(office.filePublisher.upload(company, QStringLiteral("GA.pdf"), QByteArray("v1"),
                                        QStringLiteral("application/pdf"), QString(), QString(),
                                        nullptr));
    QVERIFY(office.filePublisher.publish(company, QStringLiteral("Initial issue"), anyControl(office), nullptr));

    const InstallationContext context = vesselContext(m_vesselId, QStringLiteral("9074729"));
    Stack                     onBoard(db, context);

    // The ship may read the company's drawing — that is the point of it
    // being there (§4).
    DocumentFileState state;
    QVERIFY2(onBoard.filePublisher.stateOf(company, &state),
             qPrintable(onBoard.filePublisher.errorString()));
    QVERIFY(state.current.has_value());

    QByteArray data;
    QVERIFY(onBoard.fileVersions.data(state.current->id, &data));
    QCOMPARE(data, QByteArray("v1"));

    // And may not replace it. It arrives from the office by package in
    // step 6, and until then nothing on board may issue a revision of it.
    QVERIFY(!onBoard.filePublisher.upload(company, QStringLiteral("GA-onboard.pdf"),
                                          QByteArray("v2"),
                                          QStringLiteral("application/pdf"), QString(),
                                          QString(), nullptr));
    QVERIFY(!onBoard.filePublisher.publish(company, QStringLiteral("On board"), anyControl(onBoard), nullptr));
    QCOMPARE(rowCountOf(db, QStringLiteral("document_file_version")), 1);

    // Its own library is another matter.
    QString own;
    QVERIFY(onBoard.spaceWrites.create(m_vesselId, QString(), QStringLiteral("Port papers"),
                                       SpaceKind::File, QString(), &own));
    QVERIFY2(onBoard.filePublisher.upload(own, QStringLiteral("clearance.pdf"),
                                          QByteArray("scan"),
                                          QStringLiteral("application/pdf"), QString(),
                                          QString(), nullptr),
             qPrintable(onBoard.filePublisher.errorString()));
    QVERIFY(onBoard.filePublisher.publish(own, QStringLiteral("Rotterdam"), anyControl(onBoard), nullptr));
}

QTEST_MAIN(TestDocumentFileDocuments)
#include "tst_DocumentFileDocuments.moc"
