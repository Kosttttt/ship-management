#pragma once

#include <QDateTime>
#include <QString>

// An earlier copy of one page's draft
// (documents-polish-before-import-spec.md §1).
//
// Published text has been recoverable since step 2 — every revision is kept
// and History can compare and restore them. Draft text was not: autosave
// writes the draft three seconds after the last change, and the editor's undo
// stack dies with the editor, so pasting over a section and clicking away
// left no way back. A snapshot is what makes that recoverable.
//
// Plain data, no Qt widgets and no SQL (CLAUDE.md §4 rule 1).

// Why a snapshot was taken. A code rather than a sentence: the sentence is
// the UI's to word, and it carries a time that belongs in `takenAt`.
enum class DraftSnapshotReason {
    // The first change of an editing session — the draft *as it was before*
    // that change. A session starts when the page is opened and ends when it
    // is left.
    BeforeEditing,

    // Discard draft, which throws the unpublished change away.
    BeforeDiscarding,

    // Restoring a snapshot, or a published revision, into the draft. So a
    // restore can never lose anything either.
    BeforeRestoring,

    // Something overwrote a whole section — step 6's Word import.
    BeforeImport,
};

struct DocumentDraftSnapshot {
    QString id;
    QString pageId;

    // The draft as it was. Both together, because a title and its body are
    // one edit.
    QString title;
    QString content;

    DraftSnapshotReason reason = DraftSnapshotReason::BeforeEditing;

    // UTC, like every other instant in this program. Converted to local time
    // only for display (CLAUDE.md §6.2).
    QDateTime takenAt;
};

// The code stored in the database, and back. Free functions beside the data
// they describe, so the repository and any test agree on the spelling.
QString               draftSnapshotReasonCode(DraftSnapshotReason reason);
DraftSnapshotReason   draftSnapshotReasonFromCode(const QString& code);
