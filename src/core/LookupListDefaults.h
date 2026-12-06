#pragma once

#include <QStringList>

// The default entries of the three editable lists
// (document-control-register-spec.md §4).
//
// **Here rather than at the place that seeds each list**, because two of the
// three are seeded by the documents module and one by the shell, and a list
// of maritime vessel types is the kind of thing that gets corrected once and
// then has to be corrected again in the other copy.
//
// They are *defaults*, not a fixed set: LookupItemRepository::ensureSeeded()
// writes them into an empty list only, and from then on the office owns the
// list. Changing a name here does nothing to an installation that has already
// run once, which is exactly what §4 asks for.
namespace LookupListDefaults {

// §4, in the order the office asked for them — the common answers first,
// which is why this is not alphabetical.
inline QStringList vesselTypes()
{
    return {QStringLiteral("Bulk carrier"),
            QStringLiteral("Oil tanker"),
            QStringLiteral("Chemical tanker"),
            QStringLiteral("Gas carrier (LPG/LNG)"),
            QStringLiteral("Container ship"),
            QStringLiteral("General cargo"),
            QStringLiteral("Ro-Ro"),
            QStringLiteral("Passenger"),
            QStringLiteral("Offshore / supply"),
            QStringLiteral("Tug")};
}

// The departments that own documents in this company.
inline QStringList documentDepartments()
{
    return {QStringLiteral("Deck"),
            QStringLiteral("Engine"),
            QStringLiteral("HSEQ/SSQE"),
            QStringLiteral("Crewing"),
            QStringLiteral("Technical"),
            QStringLiteral("Operational"),
            QStringLiteral("Director (DPA, SSO)"),
            QStringLiteral("Commercial/Chartering"),
            QStringLiteral("Purchasing")};
}

// Why a revision was issued. "Content" first because it is the common
// answer, and an auditor reading a Record of Revisions is looking for the
// ones that are not Editorial.
inline QStringList documentChangeTypes()
{
    return {QStringLiteral("Content"), QStringLiteral("Editorial"),
            QStringLiteral("Formatting"), QStringLiteral("Regulatory")};
}

} // namespace LookupListDefaults
