#pragma once

#include <QDate>
#include <QDateTime>
#include <QString>

// How a revision reads on screen (document-control-register-spec.md §3.2,
// §3.4): `Rev 3 · Content · effective 15 Mar 2027`, the "Superseded by
// Rev N" mark, and the red bar's words.
//
// **Domain, not UI.** These are plain functions over plain values, and they
// are here rather than in each screen for two reasons. The wording is a
// record-keeping decision — "takes effect" versus "effective" says whether a
// revision is in force today — and six screens show a revision line. A
// seventh that worded it differently would be a document that reads as two
// different revisions depending on where you look.
namespace DocumentRevisionLine {

// "Rev 0", "Rev 3". **Zero is a real revision number** from this step on
// (§6): every document created from now on starts at Rev 0, so a 0 here is
// never a stand-in for "not published". Where that question has to be asked,
// the number is held as a std::optional<int> and this function is simply not
// called.
QString label(int number);

// "effective 15 Mar 2027", or "takes effect 15 Mar 2027" when the date is
// still in the future (§3.2). An invalid date gives an empty string: the
// revisions published before this step have no effective date, and inventing
// one would be putting words in the office's mouth.
QString effectivePhrase(const QDate& effective, const QDate& today);

// The whole line: `Rev 3 · Content · effective 15 Mar 2027`. The change type
// and the date are each left out when missing rather than shown as an empty
// gap, so an old revision reads `Rev 3` and nothing more.
QString full(int number, const QString& changeTypeName, const QDate& effective,
             const QDate& today);

// The same line, with a fallback: a revision published before this step has
// no effective date, and dropping the date altogether would make an old
// revision read as less than it is — so the day it was published is shown
// instead. `publishedAtUtc` is converted to local time for display, which is
// the one place a timestamp may be (CLAUDE.md §6 rule 2).
QString fullOrPublished(int number, const QString& changeTypeName, const QDate& effective,
                        const QDateTime& publishedAtUtc, const QDate& today);

// What an older revision is marked with in History, Revisions… and a File
// document's history (§3.4). The date is the current revision's effective
// date when it has one, and its publication date otherwise; an invalid date
// leaves it out.
QString supersededBy(int currentNumber, const QDate& currentDate);

// The red bar over an old revision (§3.4), word for word.
QString supersededBanner(int currentNumber);

// §3.4: Save as… of an old file version still works — an auditor may ask for
// it — but the saved name says what it is. "plan.pdf" becomes
// "plan-SUPERSEDED.pdf"; a name with no extension simply gains the suffix.
QString supersededFileName(const QString& fileName);

} // namespace DocumentRevisionLine
