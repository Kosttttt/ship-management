#pragma once

#include <QDateTime>
#include <QString>

// Files attached to a page (document-attachments-search-spec.md §1).
//
// Plain data and plain rules: no widgets, no SQL (CLAUDE.md §4 rule 1). The
// bytes themselves are never carried in these structs — a list of ten
// attachments would be a list of ten files in memory, and a list only ever
// needs to show a name and a size. The bytes are asked for one version at a
// time, when something is actually going to be done with them.

// One version of one attached file. Immutable: uploading a new version writes
// another row, so an old page revision still offers the file it was published
// with.
struct DocumentAttachmentVersion {
    QString id;
    QString attachmentId;

    // v1, v2, v3 … counting from 1 within the attachment.
    int sequence = 0;

    qint64  sizeBytes = 0;
    QString mimeType;

    // The name the file had on the computer it came from. What Open and
    // Save as… write it back out as.
    QString originalFileName;

    QString   note;
    QString   createdBy;
    QDateTime createdAtUtc;

    bool isValid() const { return !id.isEmpty(); }
};

// One attached file on a page, as the Attachments list shows it.
struct DocumentAttachment {
    QString id;
    QString pageId;
    QString name;
    QString description;

    // Marked for removal in the page's next published revision (§1.2). It
    // stays in the list, struck through, until then — and can be undone.
    bool removePending = false;

    // The newest version, which is what the list shows and what the next
    // published revision will record.
    DocumentAttachmentVersion latest;

    // The version this page's latest published revision was published with,
    // if any. Invalid when the file has never been published — which is what
    // makes it "new" rather than "changed".
    DocumentAttachmentVersion published;

    // What has happened to this file since the page was last published.
    //
    // Worked out from the two versions above rather than stored: a column
    // saying "this one is new" is a second answer, free to disagree with the
    // first (CLAUDE.md §6.7).
    enum class Change {
        None,       // published, and untouched since
        Added,      // never published
        NewVersion, // published, and a newer version has been uploaded
        Removed,    // published, and marked to be taken out
    };

    Change change() const
    {
        if (removePending) {
            return Change::Removed;
        }
        if (!published.isValid()) {
            return Change::Added;
        }
        return published.sequence == latest.sequence ? Change::None : Change::NewVersion;
    }

    bool isUnpublished() const { return change() != Change::None; }
};

// The limit on an attached file, and the words used to refuse one (§1.3).
//
// Here, with the entity, rather than in the repository that enforces it: it
// is a rule about attachments, the message is part of the rule, and both are
// worth testing without a database.
namespace DocumentAttachmentLimits {

// 25 MB. A manual's forms and drawings fit easily; a video or a scan of a
// whole plan approval does not, and should not — the database is copied to
// every vessel.
constexpr qint64 kMaxBytes = 25LL * 1024LL * 1024LL;

// Empty when the file may be attached, and the reason to show when it may
// not. Asked **before** anything is written, so nothing is ever half-stored.
QString refusalFor(qint64 sizeBytes, const QString& fileName);

// "1.4 MB", for the list and for the refusal message.
QString formatSize(qint64 sizeBytes);

} // namespace DocumentAttachmentLimits
