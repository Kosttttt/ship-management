#pragma once

#include "core/InstallationContext.h"

#include <QList>
#include <QString>
#include <QStringList>

class VesselRepository;

// One library in the Library drop-down (document-library-spec.md §5): the
// Company library, or one vessel's.
struct DocumentLibrary {
    // Empty = the Company library. The same convention as
    // DocumentFolder::vesselId and DocumentSpace::vesselId.
    QString vesselId;

    // What the drop-down shows: "Company", or the vessel's name.
    QString name;

    bool isCompany() const { return vesselId.isEmpty(); }
};

// **Who may see and change which library** (document-library-spec.md §4),
// answered in one place.
//
//   * Company library: visible everywhere, editable at the OFFICE only. On a
//     vessel it is read-only — those documents arrive from the office by
//     package in step 6.
//   * Vessel library: the office may see and edit every vessel's; a vessel
//     sees and edits **only its own**, and never learns another vessel's
//     exists.
//   * The standard vessel folder structure: OFFICE only.
//
// In the data layer, used by every repository in the module, because
// CLAUDE.md §3 is explicit that the vessel filter belongs in the Repository
// layer and in **one** place: "A screen that forgets would leak another
// vessel's data to a crew member." Three repositories each with their own
// copy of this rule is three chances to forget.
//
// Which vessels are visible at all comes from VesselRepository, which already
// applies the installation's scope and leaves out archived vessels — so an
// archived vessel's library disappears from the drop-down by itself, which is
// the behaviour §4.3 of the module spec asked for and this spec keeps.
class DocumentLibraryScope
{
public:
    DocumentLibraryScope(const InstallationContext& installation, VesselRepository& vessels);

    // The Company library first, then each vessel this installation may see,
    // by vessel name. What the Library drop-down lists (§5).
    bool libraries(QList<DocumentLibrary>* libraries);

    // Whether this installation may look into that library at all. An
    // unknown or archived vessel is not visible, which is a "no" rather than
    // an error.
    bool maySee(const QString& vesselId, bool* visible);

    // Whether it may change anything in it — create a folder, add a
    // document, rename, move, delete.
    bool mayEdit(const QString& vesselId, bool* editable);

    // The standard structure is the office's (§4).
    bool mayEditStandardStructure() const;

    // The sentence a repository refuses with, so all of them refuse in the
    // same words.
    static QString refusalFor(const QString& vesselId);

    QString errorString() const;

private:
    bool visibleVesselIds(QStringList* ids);

    // By value, never by reference — see InstallationContext.h.
    InstallationContext m_installation;
    VesselRepository&   m_vessels;
    QString             m_errorString;
};
