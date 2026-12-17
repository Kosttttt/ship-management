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

    // §2.4 asked that "every date editor uses the house format"; since
    // certificate-updates-spec.md §4 that means the house *entry* format,
    // because an editor is typed into rather than read.
    void aDateEditTakesTheEntryFormat();
    void thePublishDialogsEffectiveDateIsTypedInDigits();

    // certificate-updates-spec.md §4: the four ways a date is typed, all of
    // which must give the same day.
    void allDigitsGiveTheDate();
    void slashesGiveTheSameDate();
    void dotsGiveTheSameDate();
    void dashesGiveTheSameDate();
    void singleDigitPartsGiveTheSameDate();
    void enteringTheFieldSelectsTheDaySection();
    void applyingTwiceDoesNotStepTwice();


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

// Drives a real QDateEdit the way a person does: give it focus, let apply()
// put the cursor on the day, then type.
//
// QTest::keyClicks needs an exposed, active window, and the editor needs its
// first section selected before a digit will be taken at all — which is the
// job apply() does on focus-in, and the reason this helper waits for the
// queued call to have run (QTest::qWait spins the event loop).
static QDate typedInto(const QString& keys)
{
    QDateEdit edit;
    HouseDateEdit::apply(&edit);
    // A wide range, so no part of a 2026 date is clipped by a default bound.
    edit.setDateRange(QDate(1900, 1, 1), QDate(2200, 12, 31));
    edit.setDate(QDate(2000, 1, 1));
    edit.show();
    if (!QTest::qWaitForWindowExposed(&edit)) {
        return QDate();
    }
    edit.activateWindow();
    edit.setFocus();
    QTest::qWait(30); // lets the focus-in handler's queued call run

    QTest::keyClicks(&edit, keys);
    return edit.date();
}

void TestHouseDateFormat::aDateEditTakesTheEntryFormat()
{
    QDateEdit edit;
    HouseDateEdit::apply(&edit);
    edit.setDate(QDate(2026, 12, 11));

    auto* line = edit.findChild<QLineEdit*>();
    QVERIFY(line != nullptr);
    // Digits, not a month name: this is a field to type in
    // (certificate-updates-spec.md §4). What a *reader* sees is
    // HouseDate::text(), which still says 11 Dec 2026 — the assertions at the
    // top of this file.
    QCOMPARE(line->text(), QStringLiteral("11/12/2026"));
}

void TestHouseDateFormat::thePublishDialogsEffectiveDateIsTypedInDigits()
{
    // The field the developer was looking at when the month name was found.
    DocumentRevisionLineFields fields({});
    auto* edit = fields.findChild<QDateEdit*>(QStringLiteral("publishEffectiveDateEdit"));
    QVERIFY(edit != nullptr);
    edit->setDate(QDate(2026, 12, 11));

    auto* line = edit->findChild<QLineEdit*>();
    QVERIFY(line != nullptr);
    // §4 deliberately changes every date field in every module at once, so
    // the Documents module's fields are typed exactly like the certificates
    // module's. This test is here to catch it if one of them drifts.
    QCOMPARE(line->text(), QStringLiteral("11/12/2026"));
}

void TestHouseDateFormat::allDigitsGiveTheDate()
{
    QCOMPARE(typedInto(QStringLiteral("16122026")), QDate(2026, 12, 16));
}

void TestHouseDateFormat::slashesGiveTheSameDate()
{
    // The one Qt gets wrong on its own: its own handling of the format's
    // separator steps a section the finished day has already stepped, so
    // without SeparatorKeys this arrives as 16 January 2000.
    QCOMPARE(typedInto(QStringLiteral("16/12/2026")), QDate(2026, 12, 16));
}

void TestHouseDateFormat::dotsGiveTheSameDate()
{
    // "People copy dates from certificates that use dots" (§4).
    QCOMPARE(typedInto(QStringLiteral("16.12.2026")), QDate(2026, 12, 16));
}

void TestHouseDateFormat::dashesGiveTheSameDate()
{
    QCOMPARE(typedInto(QStringLiteral("16-12-2026")), QDate(2026, 12, 16));
}

void TestHouseDateFormat::singleDigitPartsGiveTheSameDate()
{
    // Here the separator is doing the work: a lone "1" could still become 10
    // to 19, so the day has not moved on by itself and the "/" has to move it.
    QCOMPARE(typedInto(QStringLiteral("1/2/2026")), QDate(2026, 2, 1));
    QCOMPARE(typedInto(QStringLiteral("1.2.2026")), QDate(2026, 2, 1));
}

void TestHouseDateFormat::enteringTheFieldSelectsTheDaySection()
{
    QDateEdit edit;
    HouseDateEdit::apply(&edit);
    edit.setDate(QDate(2026, 12, 11));
    edit.show();
    QVERIFY(QTest::qWaitForWindowExposed(&edit));
    edit.activateWindow();
    edit.setFocus();
    QTest::qWait(30);

    // Selected, not merely current: typing has to replace the day rather
    // than try to prepend a digit to it.
    QCOMPARE(edit.currentSectionIndex(), 0);
    auto* line = edit.findChild<QLineEdit*>();
    QVERIFY(line != nullptr);
    QCOMPARE(line->selectedText(), QStringLiteral("11"));
}

void TestHouseDateFormat::applyingTwiceDoesNotStepTwice()
{
    // A dialog that calls apply() on the same field twice — or a shared
    // helper that does it for every field and is then called again on reload
    // — must not end up with two filters, each stepping the section on one
    // keystroke.
    QDateEdit edit;
    HouseDateEdit::apply(&edit);
    HouseDateEdit::apply(&edit);
    edit.setDateRange(QDate(1900, 1, 1), QDate(2200, 12, 31));
    edit.setDate(QDate(2000, 1, 1));
    edit.show();
    QVERIFY(QTest::qWaitForWindowExposed(&edit));
    edit.activateWindow();
    edit.setFocus();
    QTest::qWait(30);

    QTest::keyClicks(&edit, QStringLiteral("1/2/2026"));
    QCOMPARE(edit.date(), QDate(2026, 2, 1));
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
