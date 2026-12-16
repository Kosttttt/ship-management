#pragma once

#include <QDate>
#include <QDateTime>
#include <QString>

#include <optional>

// One page of a space, as the tree and the editor see it
// (document-management-spec.md §4.2).
//
// It holds **the draft, and only the draft**. The published title and content
// are those of the page's latest revision and are deliberately not copied
// here: two copies of the same text are two things to keep in step, and the
// one that is wrong is always the one being read.
struct DocumentPage {
    QString id;
    QString spaceId;

    // Empty means top of the tree.
    QString parentId;

    int position = 0;

    // Empty when there is no unpublished change. A page with no revision at
    // all is a draft page, which is how every page starts.
    QString draftTitle;
    QString draftContent;

    // A published page in a Manual space marked for removal in the manual's
    // next revision (§6.3). Still visible, struck through, until then.
    bool withdrawPending = false;

    bool hasDraft() const { return !draftTitle.isEmpty() || !draftContent.isEmpty(); }
};

// One published revision of one page. Immutable once written: this is the
// text that was in force and the title it had at the time.
struct DocumentPageRevision {
    QString id;
    QString pageId;

    // The page's own count, which is what a Collection page shows.
    int number = 0;

    // The manual revision this belongs to, in a Manual space; empty in a
    // Collection space. This is what lets a page show the *manual's* number.
    QString spaceRevisionId;

    QString title;
    QString content;
    QString note;

    // Who published it — `created_by`, which is SYSTEM until users exist
    // (CLAUDE.md §11). Read and shown anyway, so the history has the column
    // already there when roles arrive.
    QString createdBy;

    // When it was published. Stored UTC, shown local (CLAUDE.md §6.2).
    QDateTime publishedAtUtc;

    // Why it was issued, an id into the DOCUMENT_CHANGE_TYPE list, and the
    // day it takes effect on board
    // (document-control-register-spec.md §3.2). Both empty on every revision
    // published before that step — shown as "—" rather than guessed at.
    QString changeTypeId;
    QDate   effectiveDate;
};

// One published revision of a whole manual. Immutable.
struct DocumentSpaceRevision {
    QString   id;
    QString   spaceId;
    int       number = 0;
    QString   note;
    QString   createdBy;
    QDateTime publishedAtUtc;

    // As on a page revision (§3.2).
    QString changeTypeId;
    QDate   effectiveDate;
};

// What the page view needs to show one page: the page, whichever revision is
// current, and the manual revision number to display when there is one.
//
// Assembled where the rows are read rather than by the screen, because which
// revision is "current" is a rule (the highest live number) and not a
// formatting choice (CLAUDE.md §4 rule 3).
struct DocumentPageState {
    DocumentPage page;

    // Whether anything about this page is unpublished — its text **or** its
    // files (documents-layout-spec.md §1.3).
    //
    // Filled in by DocumentPageStatus, which is the one place that question
    // is answered. Not `page.hasDraft()`: that is the text alone, and asking
    // it instead is exactly the bug §1 of that spec is about — a page whose
    // only change was an attached form looked settled everywhere except the
    // publish list.
    bool unpublishedChanges = false;

    bool                 hasPublished = false;

    // **Whether History has anything to show that is not a revision**
    // (documents-polish-before-import-spec.md §1): an earlier copy of the
    // unpublished draft.
    //
    // Here rather than asked by the screen, for this class's own reason:
    // the ⋯ menu decides whether History… is live, and the History action
    // decides whether there is anything to open. Two places asking the
    // same question separately is how they came to disagree — the menu
    // item was greyed out on a never-published section that had an earlier
    // draft waiting in it, which is the one section where losing a draft
    // cannot be undone by reverting to what was published.
    bool hasEarlierDrafts = false;
    DocumentPageRevision published;

    // The manual's number for `published`, when the page is in a Manual
    // space. Empty in a Collection space, where the page's own number is
    // shown.
    //
    // **An optional rather than a 0 meaning "none"**: since
    // document-control-register-spec.md §6, every document created starts at
    // **Rev 0**, so a 0 here is a real manual revision number. The sentinel
    // it used to be would have shown Rev 0 of a manual as the page's own
    // number instead — which is §6's "search the module for every place a
    // revision number of 0 is read as 'no revision'".
    std::optional<int> manualNumber;

    // The number the revision line shows: the manual's in a Manual space,
    // the page's own in a Collection space.
    int displayNumber() const { return manualNumber.value_or(published.number); }
};
