#pragma once

#include <QString>

// One entry of one editable short list — a vessel type, a document owner
// department, a change type (document-control-register-spec.md §4).
//
// Plain data, no behaviour: it is carried between the repository and the
// screens (CLAUDE.md §4).
struct LookupItem {
    QString id;

    // Which list it belongs to. The keys themselves are in LookupList below
    // rather than typed out at each call site.
    QString listKey;

    QString name;
    int     position = 0;

    // **Retired, not deleted** (§4): no longer offered for a new choice,
    // still shown on everything that already names it. Asked as a question
    // so that no screen tests the timestamp itself.
    bool isRetired = false;
};

// The list keys, in one place. Free text in the database on purpose — a later
// module adds its own list by writing rows, not by writing a migration
// (migration 017) — but the three that exist today are spelled out here so a
// typo is a compile error rather than an empty list.
namespace LookupList {

inline QString vesselType()
{
    return QStringLiteral("VESSEL_TYPE");
}

inline QString documentDepartment()
{
    return QStringLiteral("DOCUMENT_DEPARTMENT");
}

inline QString documentChangeType()
{
    return QStringLiteral("DOCUMENT_CHANGE_TYPE");
}

} // namespace LookupList
