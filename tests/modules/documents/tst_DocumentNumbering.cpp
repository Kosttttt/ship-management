#include "DocumentAttachmentTestSupport.h"

#include "modules/documents/domain/DocumentNumbering.h"
#include "modules/documents/domain/DocumentWords.h"
#include "modules/documents/service/DocumentPageStatus.h"
#include "modules/documents/ui/DocumentPageView.h"

#include <QLabel>
#include <QLineEdit>
#include <QTemporaryDir>
#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;

// **Numbers that are computed, never typed or stored**
// (documents-editor-redesign-spec.md §4).
//
// The rule is `CLAUDE.md` §6.7 applied to section numbers: a stored number
// goes stale the moment a section moves. The follow-ups round wrote
// "1 General" into a new manual's first section, which this round replaces —
// so the suite also checks that nothing stored carries a number.
class TestDocumentNumbering : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // §4: "1, 2, 3; a subsection of 2 is 2.1, 2.2."
    void sectionsAreNumberedByTheirPosition();
    void subsectionsContinueFromTheirParent();
    void threeLevelsDeepKeepsGoing();

    // §4: "Moving or inserting a section renumbers everything after it."
    void insertingASectionRenumbersTheRest();

    // §4: "Collections are not numbered."
    void collectionsAreNotNumbered();
    void fileDocumentsHaveNoNumbers();

    // §4: headings continue from the page's number.
    void headingsContinueFromThePageNumber();
    void goingBackUpALevelRestartsTheDeeperOnes();
    void aSkippedLevelDoesNotProduceAZero();

    // §4: "The stored content and the stored title contain no number."
    void nothingIsStoredWithANumberInIt();
    void aNewManualsFirstSectionIsCalledGeneral();

    // §4: shown in the page header, in front of the title box.
    void theHeaderDrawsTheNumberBesideTheTitle();

    // §4: "Existing titles that already begin with a typed number are left
    // alone."
    void aTypedNumberInAnOldTitleIsLeftAlone();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    // A page with just the fields numbering looks at.
    static DocumentPage pageOf(const QString& id, const QString& parentId, int position);

    QString       m_connectionName;
    QTemporaryDir m_settingsFolder;
};

void TestDocumentNumbering::init()
{
    m_connectionName = QStringLiteral("numbering_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
    QVERIFY(m_settingsFolder.isValid());
}

void TestDocumentNumbering::cleanup()
{
    closeDatabase(m_connectionName);
}

DocumentPage TestDocumentNumbering::pageOf(const QString& id, const QString& parentId,
                                           int position)
{
    DocumentPage page;
    page.id       = id;
    page.parentId = parentId;
    page.position = position;
    return page;
}

void TestDocumentNumbering::sectionsAreNumberedByTheirPosition()
{
    const QList<DocumentPage> pages = {pageOf(QStringLiteral("a"), QString(), 0),
                                       pageOf(QStringLiteral("b"), QString(), 1),
                                       pageOf(QStringLiteral("c"), QString(), 2)};

    const QHash<QString, QString> numbers =
        DocumentNumbering::forPages(pages, SpaceKind::Manual);

    QCOMPARE(numbers.value(QStringLiteral("a")), QStringLiteral("1"));
    QCOMPARE(numbers.value(QStringLiteral("b")), QStringLiteral("2"));
    QCOMPARE(numbers.value(QStringLiteral("c")), QStringLiteral("3"));
}

void TestDocumentNumbering::subsectionsContinueFromTheirParent()
{
    // 1, 2, 2.1, 2.2, 3 — the mockup's own shape.
    const QList<DocumentPage> pages = {
        pageOf(QStringLiteral("one"), QString(), 0),
        pageOf(QStringLiteral("two"), QString(), 1),
        pageOf(QStringLiteral("two-a"), QStringLiteral("two"), 0),
        pageOf(QStringLiteral("two-b"), QStringLiteral("two"), 1),
        pageOf(QStringLiteral("three"), QString(), 2)};

    const QHash<QString, QString> numbers =
        DocumentNumbering::forPages(pages, SpaceKind::Manual);

    QCOMPARE(numbers.value(QStringLiteral("one")), QStringLiteral("1"));
    QCOMPARE(numbers.value(QStringLiteral("two")), QStringLiteral("2"));
    QCOMPARE(numbers.value(QStringLiteral("two-a")), QStringLiteral("2.1"));
    QCOMPARE(numbers.value(QStringLiteral("two-b")), QStringLiteral("2.2"));
    QCOMPARE(numbers.value(QStringLiteral("three")), QStringLiteral("3"));
}

void TestDocumentNumbering::threeLevelsDeepKeepsGoing()
{
    const QList<DocumentPage> pages = {
        pageOf(QStringLiteral("one"), QString(), 0),
        pageOf(QStringLiteral("one-one"), QStringLiteral("one"), 0),
        pageOf(QStringLiteral("one-one-one"), QStringLiteral("one-one"), 0),
        pageOf(QStringLiteral("one-one-two"), QStringLiteral("one-one"), 1)};

    const QHash<QString, QString> numbers =
        DocumentNumbering::forPages(pages, SpaceKind::Manual);

    QCOMPARE(numbers.value(QStringLiteral("one-one-one")), QStringLiteral("1.1.1"));
    QCOMPARE(numbers.value(QStringLiteral("one-one-two")), QStringLiteral("1.1.2"));
}

void TestDocumentNumbering::insertingASectionRenumbersTheRest()
{
    // What was 2 becomes 3 when something is put in front of it. Nothing is
    // rewritten anywhere for this to happen, which is the point of §4.
    QList<DocumentPage> pages = {pageOf(QStringLiteral("a"), QString(), 0),
                                 pageOf(QStringLiteral("b"), QString(), 1)};
    QCOMPARE(DocumentNumbering::forPages(pages, SpaceKind::Manual).value(QStringLiteral("b")),
             QStringLiteral("2"));

    pages.insert(1, pageOf(QStringLiteral("new"), QString(), 1));
    const QHash<QString, QString> after =
        DocumentNumbering::forPages(pages, SpaceKind::Manual);
    QCOMPARE(after.value(QStringLiteral("a")), QStringLiteral("1"));
    QCOMPARE(after.value(QStringLiteral("new")), QStringLiteral("2"));
    QCOMPARE(after.value(QStringLiteral("b")), QStringLiteral("3"));
}

void TestDocumentNumbering::collectionsAreNotNumbered()
{
    const QList<DocumentPage> pages = {pageOf(QStringLiteral("a"), QString(), 0),
                                       pageOf(QStringLiteral("b"), QString(), 1)};

    const QHash<QString, QString> numbers =
        DocumentNumbering::forPages(pages, SpaceKind::Collection);

    QVERIFY(numbers.isEmpty());
    QCOMPARE(DocumentNumbering::forPage(pages, SpaceKind::Collection, QStringLiteral("a")),
             QString());
}

void TestDocumentNumbering::fileDocumentsHaveNoNumbers()
{
    QVERIFY(DocumentNumbering::forPages({}, SpaceKind::File).isEmpty());
}

void TestDocumentNumbering::headingsContinueFromThePageNumber()
{
    // §4: "in section 2.1, Heading 1 → 2.1.1, Heading 2 → 2.1.1.1."
    const QStringList numbers =
        DocumentNumbering::forHeadings(QStringLiteral("2.1"), {1, 2});

    QCOMPARE(numbers.size(), 2);
    QCOMPARE(numbers.at(0), QStringLiteral("2.1.1"));
    QCOMPARE(numbers.at(1), QStringLiteral("2.1.1.1"));
}

void TestDocumentNumbering::goingBackUpALevelRestartsTheDeeperOnes()
{
    // H1, H2, H2, H1, H2 in section 3.
    const QStringList numbers =
        DocumentNumbering::forHeadings(QStringLiteral("3"), {1, 2, 2, 1, 2});

    QCOMPARE(numbers,
             QStringList({QStringLiteral("3.1"), QStringLiteral("3.1.1"),
                          QStringLiteral("3.1.2"), QStringLiteral("3.2"),
                          QStringLiteral("3.2.1")}));
}

void TestDocumentNumbering::aSkippedLevelDoesNotProduceAZero()
{
    // A Heading 3 with no Heading 2 above it. "3.1.0.1" is not a number
    // anybody would accept in a manual.
    const QStringList numbers =
        DocumentNumbering::forHeadings(QStringLiteral("3"), {1, 3});

    QCOMPARE(numbers.at(1), QStringLiteral("3.1.1.1"));
    for (const QString& number : numbers) {
        QVERIFY2(!number.contains(QStringLiteral(".0")), qPrintable(number));
    }
}

void TestDocumentNumbering::nothingIsStoredWithANumberInIt()
{
    Stack   s(database(), officeContext());
    QString manualId;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manualId));

    QString first;
    QString second;
    QVERIFY(s.pages.create(manualId, QString(), QStringLiteral("General"), &first));
    QVERIFY(s.pages.create(manualId, QString(), QStringLiteral("Mooring"), &second));

    // The stored titles are the words only — the "2" in front of "Mooring" on
    // screen exists nowhere in the database.
    std::optional<DocumentPage> stored;
    QVERIFY(s.pages.findById(second, &stored));
    QVERIFY(stored.has_value());
    QCOMPARE(stored->draftTitle, QStringLiteral("Mooring"));

    QList<DocumentPage> pages;
    QVERIFY(s.pages.listTree(manualId, &pages));
    QCOMPARE(DocumentNumbering::forPage(pages, SpaceKind::Manual, second),
             QStringLiteral("2"));
}

void TestDocumentNumbering::aNewManualsFirstSectionIsCalledGeneral()
{
    // §4: "New Manuals' first section is therefore titled General (shown as
    // '1 General'), not '1 General' as the follow-ups round wrote."
    QCOMPARE(DocumentWords::firstChildTitle(SpaceKind::Manual), QStringLiteral("General"));

    Stack   s(database(), officeContext());
    QString manualId;
    QString pageId;
    QVERIFY(s.creation.create(QString(), QString(), QStringLiteral("Deck Manual"),
                              SpaceKind::Manual, QString(), &manualId, &pageId));

    std::optional<DocumentPage> page;
    QVERIFY(s.pages.findById(pageId, &page));
    QVERIFY(page.has_value());
    QCOMPARE(page->draftTitle, QStringLiteral("General"));

    // And it shows as "1 General".
    QList<DocumentPage> pages;
    QVERIFY(s.pages.listTree(manualId, &pages));
    QCOMPARE(DocumentNumbering::titleWithNumber(
                 DocumentNumbering::forPage(pages, SpaceKind::Manual, pageId),
                 page->draftTitle),
             QStringLiteral("1 General"));
}

void TestDocumentNumbering::theHeaderDrawsTheNumberBesideTheTitle()
{
    Stack   s(database(), officeContext());
    QString manualId;
    QString pageId;
    QVERIFY(s.creation.create(QString(), QString(), QStringLiteral("Deck Manual"),
                              SpaceKind::Manual, QString(), &manualId, &pageId));

    std::optional<DocumentSpace> space;
    QVERIFY(s.spaces.findById(manualId, &space));
    QVERIFY(space.has_value());
    std::optional<DocumentPage> page;
    QVERIFY(s.pages.findById(pageId, &page));
    QVERIFY(page.has_value());

    DocumentPageStatus status(s.revisions, s.attachments);
    DocumentPageState  state;
    QVERIFY(status.stateFor(*page, /*spaceIsManual=*/true, &state));

    DocumentPageView view(s.images);
    view.showPage(state, *space, QString(), {}, /*editable=*/true, QStringLiteral("1"));

    // The number is its own label, and the title box holds only the words —
    // so typing over the title cannot eat the number.
    auto* number = view.findChild<QLabel*>(QStringLiteral("pageNumberLabel"));
    auto* title  = view.findChild<QLineEdit*>(QStringLiteral("pageTitleEdit"));
    QVERIFY(number != nullptr);
    QVERIFY(title != nullptr);
    QCOMPARE(number->text(), QStringLiteral("1"));
    QCOMPARE(title->text(), QStringLiteral("General"));
}

void TestDocumentNumbering::aTypedNumberInAnOldTitleIsLeftAlone()
{
    // §4: "Existing titles that already begin with a typed number (test data)
    // are left alone; the developer will tidy them. Do not strip them
    // automatically." So an old "1 General" shows as "1 1 General" — which
    // looks wrong on purpose, and is how the developer finds the ones to tidy.
    Stack   s(database(), officeContext());
    QString manualId;
    QVERIFY(addDocument(s, QStringLiteral("Old Manual"), SpaceKind::Manual, &manualId));

    QString pageId;
    QVERIFY(s.pages.create(manualId, QString(), QStringLiteral("1 General"), &pageId));

    std::optional<DocumentPage> stored;
    QVERIFY(s.pages.findById(pageId, &stored));
    QVERIFY(stored.has_value());
    QCOMPARE(stored->draftTitle, QStringLiteral("1 General"));

    QList<DocumentPage> pages;
    QVERIFY(s.pages.listTree(manualId, &pages));
    QCOMPARE(DocumentNumbering::titleWithNumber(
                 DocumentNumbering::forPage(pages, SpaceKind::Manual, pageId),
                 stored->draftTitle),
             QStringLiteral("1 1 General"));
}

QTEST_MAIN(TestDocumentNumbering)
#include "tst_DocumentNumbering.moc"
