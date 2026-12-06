#pragma once

#include "modules/documents/domain/DocumentControl.h"

#include <QDateTime>
#include <QString>

// The two kinds of space (document-management-spec.md §2), which is the
// distinction the whole module turns on.
enum class SpaceKind {
    // "Not chosen yet", so a form can start with nothing selected and the
    // repository can refuse it. Never stored: migration 014's CHECK permits
    // only the two real codes.
    Unset,

    // The whole space gets Rev N, covering every page changed since Rev N−1,
    // with one note. ISM document control: only a published revision counts,
    // and a page shows the manual revision it last changed in.
    Manual,

    // Each page is published on its own and carries its own count. Circulars,
    // forms, and a vessel's own notes.
    Collection,

    // One file with versions (document-library-spec.md §2): an approved plan,
    // a drawing, any external PDF or Word document. It has no pages — its
    // bytes are in document_file_version, and publishing a new version gives
    // it a revision of its own.
    File
};

QString   kindToCode(SpaceKind kind);
SpaceKind kindFromCode(const QString& code);

// A space: a manual, a collection of circulars, or one vessel's own place to
// keep its pages.
//
// Plain data, no Qt widgets and no SQL (CLAUDE.md §4 rule 1).
struct DocumentSpace {
    QString   id;
    QString   name;
    SpaceKind kind = SpaceKind::Unset;

    // Set only for a vessel's automatic space; empty for a company space.
    // Every piece of code here asks `isVesselSpace()` rather than testing the
    // string, so the two readings cannot drift apart.
    QString vesselId;

    QString description;
    int     position = 0;

    // Which folder of that library it is in; empty means the library's top
    // level (document-library-spec.md §3).
    QString folderId;

    // ---- The control data of document-control-register-spec.md §3.1, §6 ----

    // Free text, as typed (§2): "SMS-DM-02". No format is enforced and no
    // uniqueness is checked, because the company scheme is inconsistent and
    // a program that refused a number the office actually uses is a program
    // the office works around.
    QString documentNumber;

    // The owning department, an id into the DOCUMENT_DEPARTMENT list (§4).
    // An id rather than a name, so fixing a spelling fixes it everywhere.
    QString ownerDepartmentId;

    // Which vessels it applies to (§5). The mode lives on the document; the
    // ticked types and vessels are rows beside it, read by
    // DocumentAppliesTo, because only the properties dialog and the register
    // need them.
    AppliesTo appliesTo = AppliesTo::All;

    // Months between reviews (§3.6). 0 means no periodic review, which is
    // how the nullable column reads back.
    int reviewIntervalMonths = 0;

    // **Rev 0** (§6): the number this document's first revision gets. 0 for
    // every document created from this step on, 1 for the ones that already
    // existed — their published history is never renumbered.
    int firstRevisionNumber = 1;

    // Withdrawn from use, kept as a record (§3.5). Null/empty = in use.
    // Stored rather than computed, because it is an act somebody performed
    // (CLAUDE.md §6.7).
    QDateTime archivedAtUtc;
    QString   archivedReason;

    // "Which library is this in", asked as a question rather than by testing
    // the string, so the two readings cannot drift apart. The name predates
    // the library step, when a vessel had exactly one space; it still answers
    // the same question — is this a vessel's or the company's.
    bool isVesselSpace() const { return !vesselId.isEmpty(); }

    bool isManual() const { return kind == SpaceKind::Manual; }

    // A File document has no pages, so every screen that walks a page tree
    // has to ask (§5).
    bool isFile() const { return kind == SpaceKind::File; }

    // Manual and Collection both hold pages; File does not.
    bool hasPages() const { return kind == SpaceKind::Manual || kind == SpaceKind::Collection; }

    // §3.5: an archived document is read-only everywhere, greyed in the tree,
    // and hidden unless "Show archived" is ticked. Asked as a question so
    // that no screen tests the timestamp itself.
    bool isArchived() const { return archivedAtUtc.isValid(); }
};
