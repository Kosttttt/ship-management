#pragma once

#include <QList>
#include <QString>

// A folder in a library (document-library-spec.md §2, §3).
//
// Folders only organise. They have no revisions, no history and nothing to
// publish — which is exactly what distinguishes them from documents, and why
// they are a table of their own rather than a fourth kind of document.
//
// Plain data, no Qt widgets and no SQL (CLAUDE.md §4 rule 1).
struct DocumentFolder {
    QString id;

    // **Which library.** Empty = the Company library; otherwise that
    // vessel's. The same convention as DocumentSpace::vesselId, so one answer
    // works for both halves of the tree.
    QString vesselId;

    // Empty = the top level of its library.
    QString parentId;

    QString name;
    int     position = 0;

    // The standard folder this one was created from, if it was (§2). What
    // makes Apply standard folders idempotent: the question "has this library
    // already got that folder?" is asked of a key, not of two names that
    // somebody may since have renamed.
    QString standardFolderId;

    bool isCompanyLibrary() const { return vesselId.isEmpty(); }
    bool isAtTopLevel() const { return parentId.isEmpty(); }
    bool isFromStandardStructure() const { return !standardFolderId.isEmpty(); }
};

// One folder of the standard vessel structure the office defines (§2). The
// template a vessel library starts from; nobody browses it as a library.
struct DocumentStandardFolder {
    QString id;
    QString parentId; // empty = top of the standard structure
    QString name;
    int     position = 0;

    bool isAtTopLevel() const { return parentId.isEmpty(); }
};
