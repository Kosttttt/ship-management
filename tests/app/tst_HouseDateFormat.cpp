// **One date format, in English, everywhere**
// (documents-editor-fixes-spec.md §2.4).
//
// The publish dialog showed its effective date as "11 гру 2026". Nothing was
// wrong with the format string: `QDate::toString("dd MMM yyyy")` and
// QDateEdit both take the month name from `QLocale::system()`, and this
// machine is set to Ukrainian. So an application written entirely in English
// put a Cyrillic month in the middle of one of its sentences — and would put
// a Japanese or a German one on the next machine.
//
// That matters more here than in most programs. A certificate expiry and a
// revision's effective date are read by port state control, by class
// surveyors and by a master who may share no language with the office. The
// date on a controlled document has to read the same wherever it is opened.
//
// So there is one house format, `core/HouseDate`, which formats in the C
// locale and therefore always in English. These tests hold the two widgets
// the developer actually saw to it, and then read the source of the whole
// application to find any date that still goes its own way.

#include "core/HouseDate.h"
#include "modules/documents/ui/DocumentRevisionLineFields.h"
#include "widgets/HouseDateEdit.h"

#include <QDate>
#include <QDateEdit>
#include <QDateTime>
#include <QDirIterator>
#include <QLineEdit>
#include <QRegularExpression>
#include <QtTest>

class TestHouseDateFormat : public QObject
{
    Q_OBJECT

private slots:
    // The format itself, whatever the machine is set to.
    void aDateReadsInEnglish();
    void aDateTimeReadsInEnglish();
    void anInvalidDateIsEmptyRatherThanAStrangeString();

    // §2.4: "Every date editor ... uses the house format".
    void aDateEditShowsTheHouseFormat();
    void thePublishDialogsEffectiveDateIsInEnglish();

    // §2.4: "Search for every QDateEdit / QLocale-dependent date display, not
    // only this one." Read as a rule the suite can keep.
    void noDateEditSpellsOutItsOwnDisplayFormat();
    void noDateIsFormattedWithALocalisedMonthName();

private:
    // Every .cpp and .h under src/, with its repository-relative name.
    static QList<QPair<QString, QString>> sourceFiles();
};

QList<QPair<QString, QString>> TestHouseDateFormat::sourceFiles()
{
    QList<QPair<QString, QString>> files;
    const QDir                     root(QStringLiteral(SHIP_SRC_DIR));
    if (!root.exists()) {
        return files; // the caller checks, and says which folder was missing
    }

    QDirIterator walk(root.absolutePath(), {QStringLiteral("*.cpp"), QStringLiteral("*.h")},
                      QDir::Files, QDirIterator::Subdirectories);
    while (walk.hasNext()) {
        const QString path = walk.next();
        QFile         file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            continue;
        }
        files.append({root.relativeFilePath(path), QString::fromUtf8(file.readAll())});
    }
    return files;
}

void TestHouseDateFormat::aDateReadsInEnglish()
{
    QCOMPARE(HouseDate::text(QDate(2026, 12, 11)), QStringLiteral("11 Dec 2026"));
    QCOMPARE(HouseDate::text(QDate(2027, 5, 1)), QStringLiteral("01 May 2027"));
}

void TestHouseDateFormat::aDateTimeReadsInEnglish()
{
    const QDateTime when(QDate(2026, 12, 11), QTime(7, 5));
    QCOMPARE(HouseDate::text(when), QStringLiteral("11 Dec 2026 07:05"));
}

void TestHouseDateFormat::anInvalidDateIsEmptyRatherThanAStrangeString()
{
    QCOMPARE(HouseDate::text(QDate()), QString());
    QCOMPARE(HouseDate::text(QDateTime()), QString());
}

void TestHouseDateFormat::aDateEditShowsTheHouseFormat()
{
    QDateEdit edit;
    HouseDateEdit::apply(&edit);
    edit.setDate(QDate(2026, 12, 11));

    auto* line = edit.findChild<QLineEdit*>();
    QVERIFY(line != nullptr);
    QCOMPARE(line->text(), QStringLiteral("11 Dec 2026"));
}

void TestHouseDateFormat::thePublishDialogsEffectiveDateIsInEnglish()
{
    // The field the developer was looking at when this was found.
    DocumentRevisionLineFields fields({});
    auto* edit = fields.findChild<QDateEdit*>(QStringLiteral("publishEffectiveDateEdit"));
    QVERIFY(edit != nullptr);
    edit->setDate(QDate(2026, 12, 11));

    auto* line = edit->findChild<QLineEdit*>();
    QVERIFY(line != nullptr);
    QCOMPARE(line->text(), QStringLiteral("11 Dec 2026"));
}

void TestHouseDateFormat::noDateEditSpellsOutItsOwnDisplayFormat()
{
    const QList<QPair<QString, QString>> files = sourceFiles();
    QVERIFY2(files.size() > 100,
             qPrintable(QStringLiteral("only %1 source files were read from %2 — a sweep "
                                       "that reads nothing passes for the wrong reason")
                            .arg(files.size())
                            .arg(QStringLiteral(SHIP_SRC_DIR))));

    QStringList offenders;
    for (const auto& file : files) {
        if (file.first.endsWith(QStringLiteral("widgets/HouseDateEdit.cpp"))) {
            continue; // the one place that is allowed to say it
        }
        if (file.second.contains(QStringLiteral("setDisplayFormat"))) {
            offenders.append(file.first);
        }
    }
    QVERIFY2(offenders.isEmpty(),
             qPrintable(QStringLiteral("these set a date format of their own instead of "
                                       "calling HouseDateEdit::apply(): %1")
                            .arg(offenders.join(QStringLiteral(", ")))));
}

void TestHouseDateFormat::noDateIsFormattedWithALocalisedMonthName()
{
    // "MMM" and "MMMM" take the month name from QLocale::system(). Anywhere
    // but HouseDate, that is a date that will come out in whatever language
    // the machine happens to be set to.
    const QRegularExpression localised(QStringLiteral("\"[^\"]*MMM[^\"]*\""));

    const QList<QPair<QString, QString>> files = sourceFiles();
    QVERIFY(files.size() > 100);

    QStringList offenders;
    for (const auto& file : files) {
        if (file.first.startsWith(QStringLiteral("core/HouseDate"))) {
            continue; // the one file allowed to name the pattern, and to explain it
        }
        if (localised.match(file.second).hasMatch()) {
            offenders.append(file.first);
        }
    }
    QVERIFY2(offenders.isEmpty(),
             qPrintable(QStringLiteral("these format a date with a localised month name "
                                       "instead of calling HouseDate::text(): %1")
                            .arg(offenders.join(QStringLiteral(", ")))));
}

QTEST_MAIN(TestHouseDateFormat)
#include "tst_HouseDateFormat.moc"
