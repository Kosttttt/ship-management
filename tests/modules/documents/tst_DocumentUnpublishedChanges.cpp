#include "DocumentAttachmentTestSupport.h"

#include "modules/documents/service/DocumentPageStatus.h"
#include "modules/documents/ui/DocumentAttachmentPanel.h"
#include "modules/documents/ui/DocumentHistoryActions.h"
#include "modules/documents/ui/DocumentPageView.h"
#include "modules/documents/ui/DocumentPublishDialog.h"
#include "modules/documents/ui/DocumentRevisionDialog.h"
#include "modules/documents/ui/DocumentLibraryTree.h"

#include <QFrame>
#include <QLabel>
#include <QAction>
#include <QPushButton>
#include <QSignalSpy>
#include <QTreeWidget>
#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;
using namespace DocumentAttachmentTestSupport;

// A page whose **only** change is an attached file
// (documents-layout-spec.md §1).
//
// **These are UI-level on purpose.** Every mistake §1.2 lists passed the
// repository tests: the data was right and four screens asked it the wrong
// question, so a test that only asks the repository cannot see any of it.
// What the developer saw was a missing bar, a missing marker and a Compare
// button that did nothing, and those are the things asserted here.
class TestDocumentUnpublishedChanges : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void theBarIsShownForAFileOnlyChange();
    void theTreeMarkerIsShownForAFileOnlyChange();
    void aCollectionPagesPublishButtonIsEnabledForAFileOnlyChange();
    void compareFromTheBarOpensAndNamesTheFile();
    void compareSaysSoWhenThereIsNothingToCompare();
    void theDevelopersCase_compareFromThePublishRevisionDialog();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    QString m_connectionName;
};

namespace {

// The state the screen hands the page view, built the way the screen builds
// it — through DocumentPageStatus, so the test exercises the same assembly.
DocumentPageState stateOf(Stack& s, const QString& pageId, bool manualSpace)
{
    DocumentPageStatus          status(s.revisions, s.attachments, s.snapshotRows);
    std::optional<DocumentPage> page;
    DocumentPageState           state;
    if (s.pages.findById(pageId, &page) && page.has_value()) {
        status.stateFor(*page, manualSpace, &state);
    }
    return state;
}

// A published Collection page with one published form on it, and then a
// second version of that form uploaded — the state the developer was in:
// the page's words untouched, its file changed.
struct FileOnlyChange {
    QString spaceId;
    QString pageId;
    QString attachmentId;
};

bool makeFileOnlyChange(Stack& s, FileOnlyChange* made, const QString& fileName,
                        SpaceKind kind = SpaceKind::Collection)
{
    if (kind == SpaceKind::Collection) {
        PublishedPage page;
        if (!makePublishedCollectionPage(s, QStringLiteral("Circulars"),
                                         QStringLiteral("1.2 Fire Drills"), &page)) {
            return false;
        }
        made->spaceId = page.spaceId;
        made->pageId  = page.pageId;
    } else {
        if (!addDocument(s, QStringLiteral("SMS Manual"), SpaceKind::Manual, &made->spaceId)) {
            return false;
        }
        if (!s.pages.create(made->spaceId, QString(), QStringLiteral("1.2 Fire Drills"),
                            &made->pageId)) {
            return false;
        }
        if (!s.pages.saveDraft(made->pageId, QStringLiteral("1.2 Fire Drills"),
                               paragraph(QStringLiteral("Drills are held monthly.")))) {
            return false;
        }
        if (!s.publisher.publishManual(made->spaceId, QStringLiteral("Initial issue"),
                                       anyControl(s), nullptr)) {
            return false;
        }
    }

    // v1, published with the page.
    if (!s.attachments.add(made->pageId, fileName, QString(), fileOf(QStringLiteral("v1")),
                           QString(), &made->attachmentId)) {
        return false;
    }
    const bool published =
        kind == SpaceKind::Collection
            ? s.publisher.publishPage(made->pageId, QStringLiteral("Form attached"), anyControl(s))
            : s.publisher.publishManual(made->spaceId, QStringLiteral("Form attached"),
                                        anyControl(s), nullptr);
    if (!published) {
        return false;
    }

    // v2, not published — and not a word of the page touched.
    return s.attachments.addVersion(made->attachmentId, fileName,
                                    fileOf(QStringLiteral("v2")), QString(), QString(),
                                    nullptr);
}

} // namespace

void TestDocumentUnpublishedChanges::init()
{
    m_connectionName = QStringLiteral("docunpub_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
}

void TestDocumentUnpublishedChanges::cleanup()
{
    closeDatabase(m_connectionName);
}

void TestDocumentUnpublishedChanges::theBarIsShownForAFileOnlyChange()
{
    Stack          s(database(), officeContext());
    FileOnlyChange made;
    QVERIFY2(makeFileOnlyChange(s, &made, QStringLiteral("SM 73.docx")),
             qPrintable(s.attachments.errorString()));

    const DocumentPageState state = stateOf(s, made.pageId, /*manualSpace=*/false);
    QVERIFY2(!state.page.hasDraft(), "its words are untouched, which is the whole case");
    QVERIFY2(state.unpublishedChanges, "its file changed, so the page has changed");

    std::optional<DocumentSpace> space;
    QVERIFY(s.spaces.findById(made.spaceId, &space));

    DocumentPageView view(s.images);
    view.showPage(state, *space, QStringLiteral("Rev 0"),
                  {QStringLiteral("Circulars"), state.published.title},
                  /*editable=*/true);

    // **This assertion was moved by documents-editor-redesign-spec.md §2.**
    // It looked for the "This section has unpublished changes" strip, which
    // carried Compare, Continue editing and Discard draft. §2 removes the
    // strip: there is no edit mode to continue, the page is already open for
    // writing, and Discard draft moved into the ⋯ menu. What the developer's
    // case actually needs is unchanged — the screen must say the page has
    // changed when only its file changed — so it is asserted on the two
    // things that now say so.
    auto* publish = view.findChild<QPushButton*>(QStringLiteral("publishPageButton"));
    auto* compare = view.findChild<QAction*>(QStringLiteral("compareWithPublishedAction"));
    QVERIFY(publish != nullptr);
    QVERIFY(compare != nullptr);
    QVERIFY2(publish->isEnabled(), "a file-only change is publishable");
    QVERIFY2(compare->isEnabled(), "and can be compared with what is published");
}

void TestDocumentUnpublishedChanges::theTreeMarkerIsShownForAFileOnlyChange()
{
    Stack          s(database(), officeContext());
    FileOnlyChange made;
    QVERIFY(makeFileOnlyChange(s, &made, QStringLiteral("SM 73.docx")));

    DocumentPageStatus status(s.revisions, s.attachments, s.snapshotRows);

    // document-library-spec.md §5: one tree of folders → documents → pages,
    // so a page is a child of its document rather than a top-level row.
    DocumentLibraryTree tree(s.folders, s.folderMoves, s.folderRemovals, s.spaces,
                             s.spaceWrites, s.standardApplier, s.standardFolders, s.pages,
                             s.moves, s.pageRemovals, s.revisions, s.publisher, status,
                             s.filePublisher, s.lookups, s.creation);
    tree.setLibrary(QString());
    tree.selectPage(made.spaceId, made.pageId);

    auto* widget = tree.findChild<QTreeWidget*>(QStringLiteral("documentLibraryTree"));
    QVERIFY(widget != nullptr);
    QCOMPARE(widget->topLevelItemCount(), 1); // the document

    QTreeWidgetItem* document = widget->topLevelItem(0);
    // The page, and documents-editor-redesign-spec.md §8's "+ Add page" row
    // at the end of an expanded document.
    QCOMPARE(document->childCount(), 2);

    // §5's marker, and its tooltip.
    QTreeWidgetItem* item = document->child(0);
    QVERIFY2(item->text(0).endsWith(QStringLiteral("•")), qPrintable(item->text(0)));
    QCOMPARE(item->toolTip(0), QStringLiteral("Has unpublished changes"));
}

void TestDocumentUnpublishedChanges::aCollectionPagesPublishButtonIsEnabledForAFileOnlyChange()
{
    Stack          s(database(), officeContext());
    FileOnlyChange made;
    QVERIFY(makeFileOnlyChange(s, &made, QStringLiteral("SM 73.docx")));

    std::optional<DocumentSpace> space;
    QVERIFY(s.spaces.findById(made.spaceId, &space));

    DocumentPageView view(s.images);
    view.showPage(stateOf(s, made.pageId, false), *space, QStringLiteral("Rev 0"),
                  {QStringLiteral("Circulars"), QStringLiteral("1.2 Fire Drills")},
                  /*editable=*/true);

    auto* publish = view.findChild<QPushButton*>(QStringLiteral("publishPageButton"));
    QVERIFY(publish != nullptr);
    QVERIFY2(publish->isVisibleTo(&view), "a Collection page has its own Publish");
    QVERIFY2(publish->isEnabled(), "a Collection page whose file changed could not publish");

    // And it really does publish: the button being enabled is only half the
    // claim.
    QVERIFY2(s.publisher.publishPage(made.pageId, QStringLiteral("Form v2"), anyControl(s)),
             qPrintable(s.publisher.errorString()));

    QList<DocumentAttachment> attachments;
    QVERIFY(s.attachments.listForPage(made.pageId, &attachments));
    QCOMPARE(attachments.first().published.sequence, 2);
    QCOMPARE(attachments.first().change(), DocumentAttachment::Change::None);
}

void TestDocumentUnpublishedChanges::compareFromTheBarOpensAndNamesTheFile()
{
    Stack          s(database(), officeContext());
    FileOnlyChange made;
    QVERIFY(makeFileOnlyChange(s, &made, QStringLiteral("SM 73.docx")));

    DocumentPageStatus     status(s.revisions, s.attachments, s.snapshotRows);
    DocumentHistoryActions actions(s.pages, s.revisions, s.history, s.restorer, s.images,
                                   s.attachments, s.sets, status, s.snapshots, nullptr);

    QString whyNot;
    DocumentRevisionDialog* dialog = actions.draftComparisonFor(made.pageId, &whyNot);
    QVERIFY2(dialog != nullptr, qPrintable(whyNot));

    auto* legend = dialog->findChild<QLabel*>(QStringLiteral("revisionLegend"));
    QVERIFY(legend != nullptr);

    // §1.3's legend: the words are the same, and the file is named with the
    // versions either side of the change.
    QVERIFY2(legend->text().contains(QStringLiteral("Text unchanged")),
             qPrintable(legend->text()));
    QVERIFY2(legend->text().contains(QStringLiteral("SM 73.docx v1 → v2")),
             qPrintable(legend->text()));

    dialog->deleteLater();
}

void TestDocumentUnpublishedChanges::compareSaysSoWhenThereIsNothingToCompare()
{
    // §1.3: nothing in this module fails silently. With nothing outstanding
    // there is a reason, and the reason is a sentence rather than a button
    // that does nothing.
    Stack         s(database(), officeContext());
    PublishedPage page;
    QVERIFY(makePublishedCollectionPage(s, QStringLiteral("Circulars"),
                                        QStringLiteral("1.2 Fire Drills"), &page));

    DocumentPageStatus     status(s.revisions, s.attachments, s.snapshotRows);
    DocumentHistoryActions actions(s.pages, s.revisions, s.history, s.restorer, s.images,
                                   s.attachments, s.sets, status, s.snapshots, nullptr);

    QString whyNot;
    QVERIFY(actions.draftComparisonFor(page.pageId, &whyNot) == nullptr);
    QVERIFY2(whyNot.contains(QStringLiteral("no unpublished changes")), qPrintable(whyNot));

    // And a page that is not there says that, rather than nothing.
    QVERIFY(actions.draftComparisonFor(QStringLiteral("no-such-page"), &whyNot) == nullptr);
    QVERIFY2(!whyNot.isEmpty(), "a missing page is still worth a sentence");
}

void TestDocumentUnpublishedChanges::theDevelopersCase_compareFromThePublishRevisionDialog()
{
    // **Exactly what the developer did**: page 1.2 of a Manual space, change
    // only its attached file, open Publish revision…, press Compare for 1.2.
    // It must open, and its legend must name the file.
    Stack          s(database(), officeContext());
    FileOnlyChange made;
    QVERIFY2(makeFileOnlyChange(s, &made, QStringLiteral("SM 73.docx"), SpaceKind::Manual),
             qPrintable(s.publisher.errorString()));

    // The dialog lists it as changed, which was always right.
    QList<DocumentPublisher::PendingChange> changes;
    QVERIFY2(s.publisher.pendingChanges(made.spaceId, &changes),
             qPrintable(s.publisher.errorString()));
    QCOMPARE(changes.size(), 1);
    QCOMPARE(changes.first().pageId, made.pageId);
    QCOMPARE(changes.first().kind, DocumentPublisher::PendingChange::Kind::Changed);

    DocumentPublishDialog* dialog =
        DocumentPublishDialog::forManual(QStringLiteral("SMS Manual"), 3, {}, changes, nullptr);
    QSignalSpy asked(dialog, &DocumentPublishDialog::compareRequested);

    // The Compare button on 1.2's row.
    const QList<QPushButton*> buttons =
        dialog->findChildren<QPushButton*>(QStringLiteral("comparePendingChangeButton"));
    QCOMPARE(buttons.size(), 1);
    QVERIFY2(buttons.first()->isVisibleTo(dialog), "a changed page is offered a comparison");
    buttons.first()->click();

    QCOMPARE(asked.size(), 1);
    QCOMPARE(asked.first().first().toString(), made.pageId);
    dialog->deleteLater();

    // And what the screen does with that request — the half that did nothing.
    DocumentPageStatus     status(s.revisions, s.attachments, s.snapshotRows);
    DocumentHistoryActions actions(s.pages, s.revisions, s.history, s.restorer, s.images,
                                   s.attachments, s.sets, status, s.snapshots, nullptr);

    QString                 whyNot;
    DocumentRevisionDialog* comparison = actions.draftComparisonFor(made.pageId, &whyNot);
    QVERIFY2(comparison != nullptr, qPrintable(whyNot));

    auto* legend = comparison->findChild<QLabel*>(QStringLiteral("revisionLegend"));
    QVERIFY(legend != nullptr);
    QVERIFY2(legend->text().contains(QStringLiteral("SM 73.docx v1 → v2")),
             qPrintable(legend->text()));
    comparison->deleteLater();
}

QTEST_MAIN(TestDocumentUnpublishedChanges)
#include "tst_DocumentUnpublishedChanges.moc"
