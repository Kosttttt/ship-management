#pragma once

#include <QDate>
#include <QString>
#include <QStringList>

// The rules of document control (document-control-register-spec.md §3.3,
// §3.6, §5): what status a document is in, when it is next due for review,
// and whether it applies to a given vessel.
//
// **Domain**: plain values in, plain values out. No widgets and no SQL
// (CLAUDE.md §4 rule 1), so the register, the overview, the alert provider
// and the tests all ask exactly the same functions and cannot disagree.
// §8 of the spec asks for precisely this.

// Which vessels a document applies to (§5). Stored on the document as one of
// three codes; the ticked types and vessels are rows beside it.
enum class AppliesTo {
    // Everything in the fleet. The reading of every document written before
    // anybody asked the question, which is why it is migration 018's default.
    All,

    // The vessel types ticked in the properties — "every chemical tanker".
    Types,

    // The vessels named one by one.
    Vessels
};

QString  appliesToCode(AppliesTo appliesTo);
AppliesTo appliesToFromCode(const QString& code);

// What every new revision must say about itself
// (document-control-register-spec.md §3.2): **why** it was issued and **when**
// it takes effect.
//
// One struct because the two are asked together, decided together and
// refused together: a publish that carried a change type and no effective
// date would be half a revision line, and threading two more arguments
// through the publishers one at a time is how one of them ends up carrying
// only the first.
//
// Both are required of a new revision by the service. They are nullable in
// the schema only because the revisions published before this step have
// neither, and inventing a change type for a record somebody already signed
// off is not this program's to do — those read as "—".
struct DocumentRevisionControl {
    // An id into the DOCUMENT_CHANGE_TYPE list (§4).
    QString changeTypeId;

    // The day it takes effect on board. A calendar date (CLAUDE.md §6.3),
    // which may be in the future (§3.2).
    QDate   effectiveDate;

    // What the service insists on before it writes a revision. Asked here so
    // that both publishers and both dialogs agree about what "complete"
    // means.
    bool isComplete() const { return !changeTypeId.isEmpty() && effectiveDate.isValid(); }
};

// Why the service refuses a publish, or an empty string when §3.2's revision
// line is complete.
//
// **Here rather than in each publisher.** Three publish paths exist — a
// Collection page, a whole manual, a File document — and §8 asks for the
// check to be in the service rather than only in the dialogs, so that a
// second dialog, an import or a future distribution package cannot publish a
// revision that does not say why it was issued.
QString revisionControlRefusal(const DocumentRevisionControl& control);

// §3.3. Computed, never stored, except Archived — which is an act somebody
// performed rather than a conclusion about dates (CLAUDE.md §6.7).
enum class DocumentStatus {
    Draft,     // never published
    Published, // has a revision and has not been withdrawn
    Archived   // withdrawn from use, kept as a record (§3.5)
};

DocumentStatus documentStatus(bool isArchived, bool hasRevision);

// The one word the register and the overview show.
QString documentStatusName(DocumentStatus status);

// §3.6: **the later of** (the latest revision's effective date, the latest
// recorded review) **plus the interval**. Either date may be missing; an
// invalid QDate comes back when there is no interval, or nothing to count
// from — a document nobody has ever published is not overdue for review, it
// is simply a draft.
//
// `intervalMonths` of 0 or less means "no periodic review", which is the
// honest answer for a drawing.
QDate nextReviewDue(const QDate& latestEffectiveDate, const QDate& latestReviewDate,
                    int intervalMonths);

// How a next-review date should read on screen (§3.6).
enum class ReviewUrgency {
    None,     // no interval, or nothing to count from
    Scheduled, // due, but not yet close
    DueSoon,  // within kReviewDueSoonDays — amber
    Overdue   // the day has passed — red
};

// 30 days (§3.6). A constant for now rather than an app_setting: one number
// nobody has asked to change yet is not a setting, it is a number.
constexpr int kReviewDueSoonDays = 30;

ReviewUrgency reviewUrgency(const QDate& nextDue, const QDate& today);

// How that date reads in words on the overview (§3.6): "Next review due
// 15 Mar 2027", or "Review overdue since 15 Mar 2027" once the day has
// passed. Empty when there is no date — no interval, or nothing published to
// count from — because "no review date" is said by showing nothing rather
// than by a line that says nothing.
QString nextReviewPhrase(const QDate& nextDue, const QDate& today);

// §5: does this document apply to this vessel?
//
// `vesselTypeId` empty is a vessel whose type nobody has filled in yet. Such
// a vessel matches "All" and "named" and **no type at all** — not even a
// mistaken "all types", which is how a ship would quietly be told a manual
// applied to it because its record was incomplete. The register shows a hint
// listing those vessels instead.
bool appliesToVessel(AppliesTo appliesTo, const QStringList& typeIds,
                     const QStringList& vesselIds, const QString& vesselId,
                     const QString& vesselTypeId);

// A document's whole answer to "which vessels?" — the mode and, when it is
// not All, what was ticked (§5). One struct because the three are only ever
// read and written together: a list of vessel types with the mode missing
// says nothing at all.
struct DocumentAppliesToSet {
    AppliesTo   mode = AppliesTo::All;
    QStringList typeIds;
    QStringList vesselIds;

    bool matches(const QString& vesselId, const QString& vesselTypeId) const
    {
        return appliesToVessel(mode, typeIds, vesselIds, vesselId, vesselTypeId);
    }
};
