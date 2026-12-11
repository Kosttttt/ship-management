#include "DocumentTestSupport.h"

#include "modules/documents/data/DocumentImageStore.h"
#include "modules/documents/domain/DocumentWords.h"
#include "modules/documents/ui/DocumentPageToolbar.h"
#include "modules/documents/ui/DocumentTreeMenu.h"

#include <QAction>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QRegularExpression>
#include <QToolButton>
#include <QtTest>

using namespace DocumentTestSupport;

// **One word for one thing** (documents-editor-fixes-spec.md §3.2).
//
// A Manual's children are **sections** and a Collection's are **pages**, and
// documents-discoverability-spec.md §4 put those words in one place,
// DocumentWords, so that twenty menu items could not disagree about them.
// They disagreed anyway: the tree menu said "New section", and the dialog it
// opened was titled "New page" and asked for a "Title:". Whichever word the
// reader believed, half the screen contradicted it.
//
// So this reads the source. §3.2 asks for a test that "greps the UI strings
// for mismatches", and that is what it is: no string a reader can see may
// spell out "page" unless the file is named below with the reason why its
// "page" is not a document's child. Any new one is a failure here, which is
// cheaper than finding it on screen a month later.
class TestDocumentWording : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void noScreenSpellsOutTheWordPage();
    void theWordsComeOutOfOneLookup();
    void aManualsMenuAndItsToolbarAgree();

private:
    QSqlDatabase& database()
    {
        m_openDatabase = QSqlDatabase::database(m_connectionName);
        return m_openDatabase;
    }

    // The source with its comments taken out, so an explanation of why a bug
    // happened is not read as the bug.
    static QString withoutComments(const QString& source);

    QSqlDatabase  m_openDatabase;
    QString       m_connectionName;
    QTemporaryDir m_settingsFolder;
};

void TestDocumentWording::init()
{
    QVERIFY(m_settingsFolder.isValid());
    m_connectionName = QStringLiteral("wording_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
}

void TestDocumentWording::cleanup()
{
    closeDatabase(m_connectionName);
}

QString TestDocumentWording::withoutComments(const QString& source)
{
    QString out;
    out.reserve(source.size());
    for (int at = 0; at < source.size(); ++at) {
        if (source.at(at) == QLatin1Char('/') && at + 1 < source.size()
            && source.at(at + 1) == QLatin1Char('/')) {
            while (at < source.size() && source.at(at) != QLatin1Char('\n')) {
                ++at;
            }
            out.append(QLatin1Char('\n'));
            continue;
        }
        if (source.at(at) == QLatin1Char('/') && at + 1 < source.size()
            && source.at(at + 1) == QLatin1Char('*')) {
            at += 2;
            while (at + 1 < source.size()
                   && !(source.at(at) == QLatin1Char('*')
                        && source.at(at + 1) == QLatin1Char('/'))) {
                ++at;
            }
            ++at;
            continue;
        }
        out.append(source.at(at));
    }
    return out;
}

void TestDocumentWording::noScreenSpellsOutTheWordPage()
{
    // The four files whose "page" is not a document's child. Each is here
    // with its reason, so adding a fifth is a decision somebody wrote down
    // rather than a line that slipped past.
    const QHash<QString, QString> allowed{
        // "On this page" is the panel's own name, set by
        // documents-editor-redesign-spec.md §7 and quoted again by the fixes
        // spec itself in §2.7. It is the name of a thing, not a word for a
        // manual's section.
        {QStringLiteral("DocumentPageOutline.cpp"), QStringLiteral("the panel's own name")},
        // "50 % of the page width" is the width of the printed page.
        {QStringLiteral("DocumentPictureActions.cpp"), QStringLiteral("the printed page")},
        // "Publish page" is reached only through forPage(), which
        // document-management-spec.md §6.2 confines to a Collection — where
        // "page" is the right word. A Manual publishes through forManual().
        {QStringLiteral("DocumentPublishDialog.cpp"), QStringLiteral("a Collection only")},
        // Search runs across the whole library, both kinds of document at
        // once, so it cannot use either word.
        {QStringLiteral("DocumentSearchPanel.cpp"), QStringLiteral("the whole library")},
    };

    const QDir           folder(QStringLiteral(SHIP_SRC_DIR) + QStringLiteral("/modules/documents/ui"));
    const QStringList    files = folder.entryList({QStringLiteral("*.cpp")}, QDir::Files);
    QVERIFY2(files.size() > 20,
             qPrintable(QStringLiteral("read %1 files from %2 — the sweep found nothing to "
                                       "read, so it would pass for the wrong reason")
                            .arg(files.size())
                            .arg(folder.path())));

    // A string literal holding "page" or "pages" as a whole word. "pageId",
    // "newPageAction" and "pageNumber" are names, not words a reader sees.
    static const QRegularExpression literal(QStringLiteral("\"[^\"]*\""));
    static const QRegularExpression word(QStringLiteral("\\b[Pp]ages?\\b"));

    QStringList offences;
    for (const QString& name : files) {
        if (allowed.contains(name)) {
            continue;
        }
        QFile file(folder.filePath(name));
        QVERIFY2(file.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(name));
        const QString source = withoutComments(QString::fromUtf8(file.readAll()));

        QRegularExpressionMatchIterator found = literal.globalMatch(source);
        while (found.hasNext()) {
            const QString said = found.next().captured(0);
            if (word.match(said).hasMatch()) {
                offences.append(QStringLiteral("%1: %2").arg(name, said));
            }
        }
    }

    QVERIFY2(offences.isEmpty(),
             qPrintable(QStringLiteral("a Manual's children are sections, so these must ask "
                                       "DocumentWords for the word:\n%1")
                            .arg(offences.join(QStringLiteral("\n")))));
}

void TestDocumentWording::theWordsComeOutOfOneLookup()
{
    // What the rest of the module is relying on, asserted here rather than
    // assumed by thirty call sites.
    QCOMPARE(DocumentWords::child(SpaceKind::Manual), QStringLiteral("section"));
    QCOMPARE(DocumentWords::child(SpaceKind::Collection), QStringLiteral("page"));
    QCOMPARE(DocumentWords::childCapitalised(SpaceKind::Manual), QStringLiteral("Section"));
    QCOMPARE(DocumentWords::childPlural(SpaceKind::Manual), QStringLiteral("sections"));

    // DocumentWords' own warning about %n, which §3.2 found still live in
    // the delete confirmation: "Its 3 page(s) beneath it go with it."
    QCOMPARE(DocumentWords::childCount(SpaceKind::Manual, 3), QStringLiteral("3 sections"));
    QCOMPARE(DocumentWords::childCount(SpaceKind::Manual, 1), QStringLiteral("1 section"));
}

void TestDocumentWording::aManualsMenuAndItsToolbarAgree()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));

    DocumentTreeMenu menu(nullptr);
    menu.update(/*hasSpace=*/true, /*hasPage=*/true, /*editable=*/true,
                /*withdrawing=*/false, SpaceKind::Manual);

    auto* newHere = menu.findChild<QAction*>(QStringLiteral("newPageAction"));
    QVERIFY(newHere != nullptr);
    QCOMPARE(newHere->text(), QStringLiteral("New section"));

    DocumentSpace manual;
    manual.kind = SpaceKind::Manual;
    manual.name = QStringLiteral("SMS");

    DocumentPageToolbar toolbar;
    toolbar.showFor(DocumentPageState(), manual, QString(), /*editable=*/true);

    auto* more = toolbar.findChild<QToolButton*>(QStringLiteral("pageMoreButton"));
    QVERIFY(more != nullptr);
    QCOMPARE(more->toolTip(), QStringLiteral("More actions for this section"));
}

QTEST_MAIN(TestDocumentWording)
#include "tst_DocumentWording.moc"
