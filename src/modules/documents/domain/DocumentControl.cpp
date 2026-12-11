#include "modules/documents/domain/DocumentControl.h"

#include "core/HouseDate.h"

QString appliesToCode(AppliesTo appliesTo)
{
    switch (appliesTo) {
    case AppliesTo::All:
        return QStringLiteral("ALL");
    case AppliesTo::Types:
        return QStringLiteral("TYPES");
    case AppliesTo::Vessels:
        return QStringLiteral("VESSELS");
    }
    return QStringLiteral("ALL");
}

AppliesTo appliesToFromCode(const QString& code)
{
    if (code == QStringLiteral("TYPES")) {
        return AppliesTo::Types;
    }
    if (code == QStringLiteral("VESSELS")) {
        return AppliesTo::Vessels;
    }
    // Anything else, including an empty string from an older row, reads as
    // "all vessels" — the same reading migration 018's DEFAULT gives.
    return AppliesTo::All;
}

DocumentStatus documentStatus(bool isArchived, bool hasRevision)
{
    // Archived first: a withdrawn document that still has its revisions is
    // archived, not published. §3.3 puts them in this order for that reason.
    if (isArchived) {
        return DocumentStatus::Archived;
    }
    return hasRevision ? DocumentStatus::Published : DocumentStatus::Draft;
}

QString documentStatusName(DocumentStatus status)
{
    switch (status) {
    case DocumentStatus::Draft:
        return QStringLiteral("Draft");
    case DocumentStatus::Published:
        return QStringLiteral("Published");
    case DocumentStatus::Archived:
        return QStringLiteral("Archived");
    }
    return QString();
}

QDate nextReviewDue(const QDate& latestEffectiveDate, const QDate& latestReviewDate,
                    int intervalMonths)
{
    if (intervalMonths <= 0) {
        return QDate(); // no periodic review (§3.6)
    }

    // The later of the two, each of which may be missing.
    QDate from = latestEffectiveDate;
    if (latestReviewDate.isValid() && (!from.isValid() || latestReviewDate > from)) {
        from = latestReviewDate;
    }
    if (!from.isValid()) {
        return QDate(); // nothing to count from
    }

    // QDate::addMonths does the right thing at the end of a month: 31 Jan
    // plus one month is 28 February, not 3 March. Hand-rolled month
    // arithmetic is exactly the mistake the anniversary-dates fix was about.
    return from.addMonths(intervalMonths);
}

ReviewUrgency reviewUrgency(const QDate& nextDue, const QDate& today)
{
    if (!nextDue.isValid() || !today.isValid()) {
        return ReviewUrgency::None;
    }
    if (nextDue < today) {
        return ReviewUrgency::Overdue;
    }
    // The due day itself counts as due soon rather than overdue: a review
    // booked for today has not been missed.
    return today.daysTo(nextDue) <= kReviewDueSoonDays ? ReviewUrgency::DueSoon
                                                       : ReviewUrgency::Scheduled;
}

QString nextReviewPhrase(const QDate& nextDue, const QDate& today)
{
    if (!nextDue.isValid()) {
        return QString();
    }

    // The same date spelling as everywhere else on screen.
    const QString when = HouseDate::text(nextDue);
    if (today.isValid() && nextDue < today) {
        return QStringLiteral("Review overdue since %1").arg(when);
    }
    return QStringLiteral("Next review due %1").arg(when);
}

bool appliesToVessel(AppliesTo appliesTo, const QStringList& typeIds,
                     const QStringList& vesselIds, const QString& vesselId,
                     const QString& vesselTypeId)
{
    switch (appliesTo) {
    case AppliesTo::All:
        return true;
    case AppliesTo::Types:
        // A vessel with no type matches no type, deliberately — see the
        // header.
        return !vesselTypeId.isEmpty() && typeIds.contains(vesselTypeId);
    case AppliesTo::Vessels:
        return !vesselId.isEmpty() && vesselIds.contains(vesselId);
    }
    return false;
}

QString revisionControlRefusal(const DocumentRevisionControl& control)
{
    // §2: the change type is **required** on every new revision. A Record of
    // Revisions whose entries do not say whether a change was editorial or
    // regulatory is a list an auditor cannot use, which is the whole reason
    // the column exists.
    if (control.changeTypeId.isEmpty()) {
        return QStringLiteral("Choose what kind of change this revision is before publishing it.");
    }

    // §3.2: a date, defaulting to today in the dialog and allowed to be in
    // the future. Refused when missing rather than quietly set to today here:
    // the day a revision takes effect on board is the office's statement, not
    // this program's guess.
    if (!control.effectiveDate.isValid()) {
        return QStringLiteral("Give the date this revision takes effect before publishing it.");
    }
    return QString();
}
