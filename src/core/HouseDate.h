#pragma once

#include <QString>

class QDate;
class QDateTime;
class QLocale;

// **The house date format: `dd MMM yyyy`, always in English**
// (documents-editor-fixes-spec.md §2.4).
//
// Why this exists. `QDate::toString("dd MMM yyyy")` and `QDateEdit` both take
// the month name from `QLocale::system()`, so on a machine set to Ukrainian
// the publish dialog read "11 гру 2026" in the middle of an otherwise English
// screen, and on the next machine it would read something else again. Nothing
// was wrong with any one of the twenty-odd places that formatted a date; they
// were all written the same way, and they were all wrong together.
//
// **Why English rather than the reader's own language.** A certificate
// expiry, a survey window and a revision's effective date are read by port
// state control, by class surveyors and by a master who may share no language
// with the office. A controlled document has to say the same thing wherever
// it is opened, and English is the working language of the trade. The day
// comes first because that is how a date is written at sea and in IMO
// documents, and the month is spelt so that 11/12 can never be read as
// 12 November.
//
// Stored dates are a separate matter and are not this file's business:
// `CLAUDE.md` §6.3 keeps them as ISO-8601 `yyyy-MM-dd` text. This is only how
// one is shown to a reader.
namespace HouseDate {

// "dd MMM yyyy" — for anything that has to be given the pattern itself.
QString dateFormat();

// "dd/MM/yyyy" — the format a date is **typed** in, which is a different
// question from how one is **read** (certificate-updates-spec.md §4).
//
// Both are needed because a QDateEdit does two jobs at once. Spelling the
// month out is the right way to show a date to a reader: "11 Dec 2026" can
// never be misread the way 11/12/2026 can. But *typing* one is another
// matter — a QDateEdit whose month section is spelled "MMM" takes letters
// there, so entering a date by hand means typing or scrolling to a month
// name, and the developer reported that as the slowest part of adding a
// certificate.
//
// So entry fields use all digits, and displayed dates keep the month name.
// Nothing a reader sees changes: tables, tooltips, reason lines, labels and
// the PDF statement all go through text() below and are untouched.
QString entryFormat();


// "dd MMM yyyy HH:mm", for the places that show a time as well.
QString dateTimeFormat();

// The locale the two above are rendered in: the C locale, whose month names
// are the English abbreviations. Exposed so a date editor can be put into
// the same one.
QLocale locale();

// A date as a reader sees it, or an empty string if it is not a real date —
// never "Invalid" or a half-filled pattern.
QString text(const QDate& date);

// The same with a time. The caller converts to local time first where that
// is what it means: this does not guess, because some of these values are
// calendar dates and some are instants (`CLAUDE.md` §6.2, §6.3).
QString text(const QDateTime& when);

} // namespace HouseDate
