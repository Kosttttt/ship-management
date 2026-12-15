#include "DocumentAttachmentTestSupport.h"

#include "modules/documents/ui/DocumentPageView.h"
#include "modules/documents/ui/DocumentReferenceCopier.h"
#include "modules/documents/ui/DocumentRichEdit.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QMenu>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;

// **Copy reference, from the menus that offer it**
// (documents-polish-before-import-spec.md §2).
//
// The wording itself is tst_DocumentReference's — one domain function, asked
// by four menus. These cases press the menus: that the item is there, that
// it cites the part that was right-clicked and not the page before it, and
// that what lands on the clipboard is what the item promised.
class TestDocumentCopyReference : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void theItemCitesTheHeadingTheCursorIsIn();
    void aboveTheFirstHeadingItCitesTheSectionItself();
    void theReadingViewOffersItToo();
    void aCollectionPageIsCitedByName();
    void aFileDocumentIsCitedByName();
    void whatIsCopiedIsWhatTheItemPromised();

private:
    QSqlDatabase& database()
    {
        m_database = QSqlDatabase::database(m_connectionName);
        return m_database;
    }

    static bool stateOf(Stack& s, const QString& pageId, DocumentPageState* state);
    static bool documentOf(Stack& s, const QString& id, DocumentSpace* space);

    // The Copy reference item of a menu built over this widget at this
    // point, or nullptr. Built and read without ever showing the menu: an
    // exec() in a test is a test that hangs.
    static QAction* copyItemOf(DocumentRichEdit* text, QMenu* menu);

    QSqlDatabase  m_database;
    QString       m_connectionName;
    QTemporaryDir m_settingsFolder;
};

void TestDocumentCopyReference::init()
{
    m_connectionName = QStringLiteral("copyref_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
    QVERIFY(m_settingsFolder.isValid());
}

void TestDocumentCopyReference::cleanup()
{
    closeDatabase(m_connectionName);
}

bool TestDocumentCopyReference::stateOf(Stack& s, const QString& pageId,
                                        DocumentPageState* state)
{
    std::optional<DocumentPage> page;
    if (!s.pages.findById(pageId, &page) || !page.has_value()) {
        return false;
    }
    return s.status.stateFor(*page, /*spaceIsManual=*/true, state);
}

bool TestDocumentCopyReference::documentOf(Stack& s, const QString& id, DocumentSpace* space)
{
    std::optional<DocumentSpace> found;
    if (!s.spaces.findById(id, &found) || !found.has_value()) {
        return false;
    }
    *space = *found;
    return true;
}

QAction* TestDocumentCopyReference::copyItemOf(DocumentRichEdit* text, QMenu* menu)
{
    Q_UNUSED(text);
    for (QAction* action : menu->actions()) {
        if (action->objectName() == QStringLiteral("copyReferenceAction")) {
            return action;
        }
    }
    return nullptr;
}

// §2: "Right-click a **heading** in the editor … It puts on the clipboard
// `Safety Management Manual (SMM-01) §4.3.2`."
void TestDocumentCopyReference::theItemCitesTheHeadingTheCursorIsIn()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Safety Management Manual"), SpaceKind::Manual,
                        &manual));
    {
        DocumentControlWrites::Properties properties;
        properties.documentNumber = QStringLiteral("SMM-01");
        QVERIFY(s.controlWrites.saveProperties(manual, properties));
    }

    QString first;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("Introduction"), &first));
    QString section;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("Mooring"), &section));
    QVERIFY(s.pages.saveDraft(section, QStringLiteral("Mooring"),
                              QStringLiteral("<h1>Purpose</h1><p>Words.</p>"
                                             "<h1>Snap-back zones</h1><p>More words.</p>")));

    DocumentSpace document;
    QVERIFY(documentOf(s, manual, &document));
    DocumentPageState state;
    QVERIFY(stateOf(s, section, &state));

    DocumentPageView view(s.images);
    // Section 2 of the manual: "Mooring" is the second page, so its headings
    // are 2.1 and 2.2.
    view.showPage(state, document, QStringLiteral("Rev 1 in force"),
                  {QStringLiteral("Safety Management Manual"), QStringLiteral("Mooring")},
                  /*editable=*/true, QStringLiteral("2"));
    QVERIFY(view.isEditing());

    auto* editor = view.findChild<DocumentRichEdit*>(QStringLiteral("documentEditor"));
    QVERIFY(editor != nullptr);

    // Put the cursor inside the second heading's own paragraph.
    QTextCursor cursor = editor->textCursor();
    cursor.movePosition(QTextCursor::End);
    editor->setTextCursor(cursor);

    // The number under the cursor, which is what the item will cite.
    QVERIFY2(!editor->headingNumberAtCursor().isEmpty(),
             "the cursor is under a heading, so there is a number to cite");
    QCOMPARE(editor->headingNumberAtCursor(), QStringLiteral("2.2"));

    // And the menu the view builds carries it.
    QContextMenuEvent event(QContextMenuEvent::Mouse, editor->cursorRect().center(),
                            editor->mapToGlobal(editor->cursorRect().center()));
    QMenu* real = editor->buildContextMenu(&event);
    QAction* copy = copyItemOf(editor, real);
    QVERIFY2(copy != nullptr, "Copy reference must be on the editor's menu");
    QCOMPARE(copy->toolTip(),
             QString::fromUtf8("Safety Management Manual (SMM-01) §2.2"));
    delete real;
}

// Right-clicking in the body above the first heading: the page itself is
// what there is to cite.
void TestDocumentCopyReference::aboveTheFirstHeadingItCitesTheSectionItself()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    QString section;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("General"), &section));
    QVERIFY(s.pages.saveDraft(section, QStringLiteral("General"),
                              QStringLiteral("<p>An opening paragraph.</p><h1>Later</h1>")));

    DocumentSpace document;
    QVERIFY(documentOf(s, manual, &document));
    DocumentPageState state;
    QVERIFY(stateOf(s, section, &state));

    DocumentPageView view(s.images);
    view.showPage(state, document, QStringLiteral("Rev 1 in force"),
                  {QStringLiteral("Deck Manual"), QStringLiteral("General")},
                  /*editable=*/true, QStringLiteral("1"));

    auto* editor = view.findChild<DocumentRichEdit*>(QStringLiteral("documentEditor"));
    QVERIFY(editor != nullptr);
    QTextCursor cursor = editor->textCursor();
    cursor.movePosition(QTextCursor::Start);
    editor->setTextCursor(cursor);

    QCOMPARE(editor->headingNumberAtCursor(), QString());

    QContextMenuEvent event(QContextMenuEvent::Mouse, editor->cursorRect().center(),
                            editor->mapToGlobal(editor->cursorRect().center()));
    QMenu*   real = editor->buildContextMenu(&event);
    QAction* copy = copyItemOf(editor, real);
    QVERIFY(copy != nullptr);
    QCOMPARE(copy->toolTip(), QString::fromUtf8("Deck Manual §1"));
    delete real;
}

// §2: "in the editor, Preview or reading view". All three are the same two
// widgets; this is the reading one.
void TestDocumentCopyReference::theReadingViewOffersItToo()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    QString section;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("General"), &section));
    QVERIFY(s.pages.saveDraft(section, QStringLiteral("General"),
                              QStringLiteral("<h1>Purpose</h1><p>Words.</p>")));
    QVERIFY(s.publisher.publishManual(manual, QStringLiteral("Initial issue"), anyControl(s)));

    DocumentSpace document;
    QVERIFY(documentOf(s, manual, &document));
    DocumentPageState state;
    QVERIFY(stateOf(s, section, &state));

    DocumentPageView view(s.images);
    // Read-only: a vessel looking at a company manual, which is the case
    // where Copy reference matters most — you cannot edit it, you are
    // quoting it.
    view.showPage(state, document, QStringLiteral("Rev 1 in force"),
                  {QStringLiteral("Deck Manual"), QStringLiteral("General")},
                  /*editable=*/false, QStringLiteral("1"));
    QVERIFY(!view.isEditing());

    auto* reader = view.findChild<DocumentRichEdit*>(QStringLiteral("documentReader"));
    QVERIFY2(reader != nullptr, "the reading view");

    QContextMenuEvent event(QContextMenuEvent::Mouse, QPoint(4, 4),
                            reader->mapToGlobal(QPoint(4, 4)));
    QMenu*   real = reader->buildContextMenu(&event);
    QAction* copy = copyItemOf(reader, real);
    QVERIFY2(copy != nullptr, "Copy reference must be on the reading view's menu too");
    QVERIFY2(copy->toolTip().startsWith(QStringLiteral("Deck Manual")),
             qPrintable(copy->toolTip()));
    delete real;
}

// §2: "Collections and File documents have no numbers: their item reads
// `Circulars (CIR) — \"Ballast water exchange\"`".
void TestDocumentCopyReference::aCollectionPageIsCitedByName()
{
    Stack   s(database(), officeContext());
    QString collection;
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, &collection));
    {
        DocumentControlWrites::Properties properties;
        properties.documentNumber = QStringLiteral("CIR");
        QVERIFY(s.controlWrites.saveProperties(collection, properties));
    }

    DocumentSpace document;
    QVERIFY(documentOf(s, collection, &document));

    DocumentReferenceCopier copier(nullptr);
    copier.setDocument(document);
    copier.setPart(QString(), QStringLiteral("Ballast water exchange"));

    QCOMPARE(copier.referenceText(),
             QString::fromUtf8("Circulars (CIR) — “Ballast water exchange”"));
}

void TestDocumentCopyReference::aFileDocumentIsCitedByName()
{
    Stack   s(database(), officeContext());
    QString file;
    QVERIFY(addDocument(s, QStringLiteral("Fleet Instruction 01"), SpaceKind::File, &file));

    DocumentSpace document;
    QVERIFY(documentOf(s, file, &document));

    DocumentReferenceCopier copier(nullptr);
    copier.setDocument(document);
    copier.setPart(QString(), QStringLiteral("Fleet Instruction 01"));

    QCOMPARE(copier.referenceText(),
             QString::fromUtf8(
                 "Fleet Instruction 01 — “Fleet Instruction 01”"));
}

// The item promises a reference in its tooltip; clicking it must put that
// exact text on the clipboard and say so.
void TestDocumentCopyReference::whatIsCopiedIsWhatTheItemPromised()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    {
        DocumentControlWrites::Properties properties;
        properties.documentNumber = QStringLiteral("DM-1");
        QVERIFY(s.controlWrites.saveProperties(manual, properties));
    }

    DocumentSpace document;
    QVERIFY(documentOf(s, manual, &document));

    DocumentReferenceCopier copier(nullptr);
    copier.setDocument(document);
    copier.setPart(QStringLiteral("3"), QStringLiteral("Mooring"));

    QMenu menu;
    copier.addItemTo(&menu, QStringLiteral("3.2"));

    QAction* copy = nullptr;
    for (QAction* action : menu.actions()) {
        if (action->objectName() == QStringLiteral("copyReferenceAction")) {
            copy = action;
        }
    }
    QVERIFY(copy != nullptr);

    const QString promised = copy->toolTip();
    QCOMPARE(promised, QString::fromUtf8("Deck Manual (DM-1) §3.2"));

    QApplication::clipboard()->clear();
    QSignalSpy copied(&copier, &DocumentReferenceCopier::copied);
    copy->trigger();

    QCOMPARE(copied.size(), 1);
    QCOMPARE(copied.first().first().toString(), promised);
    QCOMPARE(QApplication::clipboard()->text(), promised);
}

QTEST_MAIN(TestDocumentCopyReference)
#include "tst_DocumentCopyReference.moc"
