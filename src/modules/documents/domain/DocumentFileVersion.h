#pragma once

#include <QDateTime>
#include <QString>

#include <optional>

// One uploaded version of a File document (document-library-spec.md §2, §3).
//
// Immutable once written, like an attachment version (015) and for the same
// reason: Rev 2 of an approved plan must still hand out the file Rev 2 was
// approved with. The bytes are deliberately **not** here — a list of twelve
// versions would be a list of twelve blobs — and are read on demand by
// DocumentFileVersions::data().
//
// Plain data, no Qt widgets and no SQL (CLAUDE.md §4 rule 1).
struct DocumentFileVersion {
    QString id;
    QString spaceId;

    // v1, v2, v3 … counting from 1 within the document, never reused.
    int sequence = 0;

    qint64  sizeBytes = 0;
    QString mimeType;
    QString originalFileName;

    // The office's own words for this revision of the file: "Rev 3 —
    // approved DNV 12 May 2024" (§2). Free text, because what a class society
    // writes on an approved plan is not this program's to format.
    QString label;

    QString   note;
    QDateTime uploadedAt;

    // The published revision number this version is, when it has been
    // published — the document's own Rev N, from document_space_revision.
    // Absent while the version is still pending.
    //
    // Not stored on the version row: it is read back through the revision
    // that names it, so there is one answer to "which revision is this"
    // rather than two that can disagree (CLAUDE.md §6.7).
    std::optional<int> publishedAs;

    bool isPublished() const { return publishedAs.has_value(); }
};

// What a File document looks like right now: the version in force, and
// anything uploaded since.
//
// Worked out from the rows at the moment it is asked for, never stored — the
// same rule as a certificate's status and a page's "has unpublished changes"
// (CLAUDE.md §6.7).
struct DocumentFileState {
    // The version the document's latest revision names. Absent for a File
    // document that has been created but never published — which is how a new
    // one starts, exactly as a page with no revision does.
    std::optional<DocumentFileVersion> current;

    // Uploaded after that revision, newest last. More than one is possible:
    // somebody may upload twice before publishing.
    QList<DocumentFileVersion> pending;

    bool hasUnpublishedChanges() const { return !pending.isEmpty(); }

    // What Open and Save as… act on: the pending version if there is one,
    // because that is what the person just uploaded and is looking at;
    // otherwise the published one.
    std::optional<DocumentFileVersion> latest() const
    {
        return pending.isEmpty() ? current : std::optional<DocumentFileVersion>(pending.last());
    }
};
