-- 015: attachments on a page, and what search looks through
-- (document-attachments-search-spec.md §1.3, §2.3).
--
-- **Attached files live in the database**, like page pictures (014's
-- document_image) and unlike certificate attachments, which are files in a
-- folder. Decided with the developer, for two reasons that are specific to
-- manuals: every backup then holds them, and in step 6 a manual travels to a
-- vessel inside one package with its pages. A folder beside the database is a
-- folder that arrives separately, or not at all.

-- One row per attached file on a page. The file's *contents* are not here —
-- each version has its own row below, so that an old page revision still
-- offers the file as it was when that revision was published.
CREATE TABLE document_attachment (
    id             TEXT PRIMARY KEY NOT NULL,
    page_id        TEXT NOT NULL,

    -- What the list shows. Taken from the file's name when it is attached,
    -- and the thing search looks through (§2.2).
    name           TEXT NOT NULL,
    description    TEXT,

    -- Marked for removal in the page's next published revision (§1.2), the
    -- same shape as document_page.withdraw_pending in 014 and for the same
    -- reason: removing a controlled form from a manual is a change to the
    -- manual, so it waits for a revision and can be undone until then. The
    -- row is soft-deleted when that revision is published.
    remove_pending INTEGER NOT NULL DEFAULT 0,

    created_at     TEXT NOT NULL,
    created_by     TEXT NOT NULL,
    updated_at     TEXT NOT NULL,
    updated_by     TEXT NOT NULL,
    is_deleted     INTEGER NOT NULL DEFAULT 0,
    origin_node    TEXT NOT NULL,
    revision       INTEGER NOT NULL DEFAULT 1,

    FOREIGN KEY (page_id) REFERENCES document_page (id)
);

CREATE INDEX idx_document_attachment_page
    ON document_attachment (page_id, is_deleted, name);

-- One row per version of one attached file. **Immutable**: uploading a new
-- version writes another row and never touches this one, which is what lets
-- Rev 2 of a page still hand out the form that Rev 2 was published with.
CREATE TABLE document_attachment_version (
    id                 TEXT PRIMARY KEY NOT NULL,
    attachment_id      TEXT NOT NULL,

    -- v1, v2, v3 … counting from 1 within the attachment. Never reused, even
    -- if a version row were ever deleted: two files calling themselves v2 is
    -- not something a record survives.
    sequence           INTEGER NOT NULL,

    data               BLOB NOT NULL,

    -- Written next to the blob rather than asked of it, because "how big is
    -- this file" is asked by every list and reading a 25 MB blob to count its
    -- bytes is not the way to answer it. Not a derived value in the sense
    -- CLAUDE.md §6.7 forbids: the blob it describes can never change.
    size_bytes         INTEGER NOT NULL,

    mime_type          TEXT,

    -- The name the file had on the computer it came from, kept for Save as…
    -- and Open, which write it back out under that name.
    original_file_name TEXT NOT NULL,

    note               TEXT,

    created_at         TEXT NOT NULL,
    created_by         TEXT NOT NULL,
    updated_at         TEXT NOT NULL,
    updated_by         TEXT NOT NULL,
    is_deleted         INTEGER NOT NULL DEFAULT 0,
    origin_node        TEXT NOT NULL,
    revision           INTEGER NOT NULL DEFAULT 1,

    FOREIGN KEY (attachment_id) REFERENCES document_attachment (id),
    UNIQUE (attachment_id, sequence)
);

CREATE INDEX idx_document_attachment_version_attachment
    ON document_attachment_version (attachment_id, is_deleted, sequence);

-- Which attachment versions a page revision was published with (§1.2).
--
-- This is the table that makes an attachment part of the published record
-- rather than a file that happens to be lying next to a page: the history of
-- Rev 2 shows Rev 2's files, and a comparison can say "v2 → v3".
CREATE TABLE document_page_revision_attachment (
    id                    TEXT PRIMARY KEY NOT NULL,
    page_revision_id      TEXT NOT NULL,
    attachment_version_id TEXT NOT NULL,

    created_at            TEXT NOT NULL,
    created_by            TEXT NOT NULL,
    updated_at            TEXT NOT NULL,
    updated_by            TEXT NOT NULL,
    is_deleted            INTEGER NOT NULL DEFAULT 0,
    origin_node           TEXT NOT NULL,
    revision              INTEGER NOT NULL DEFAULT 1,

    FOREIGN KEY (page_revision_id) REFERENCES document_page_revision (id),
    FOREIGN KEY (attachment_version_id) REFERENCES document_attachment_version (id),
    UNIQUE (page_revision_id, attachment_version_id)
);

CREATE INDEX idx_document_page_revision_attachment_revision
    ON document_page_revision_attachment (page_revision_id);

-- A published revision's text, with the HTML taken out (§2.3).
--
-- Page content is HTML, so searching it directly would match tags and miss
-- words split by them. This is the one stored derived value CLAUDE.md §6.7
-- has no quarrel with, and the reason is the whole of why: the row it belongs
-- to is **immutable**. A page revision is never edited, so its plain text can
-- never go stale — unlike a certificate's status, which §6.7 forbids storing
-- because it is true only on the day it was written.
--
-- NULL means "not worked out yet", which is what every revision published
-- before this migration is. They are filled in once, by code, at the first
-- start after it (DocumentSearchIndex::fillInMissing).
ALTER TABLE document_page_revision ADD COLUMN plain_text TEXT;

-- The full-text index over that plain text.
--
-- FTS5 is in the SQLite that ships with this project's Qt (3.53.0) — checked
-- with a real CREATE VIRTUAL TABLE in tst_DocumentSearch rather than assumed,
-- because the driver is built by somebody else and could change.
--
-- **This is an index, not a table of record**, which is why it alone has none
-- of the audit and sync columns CLAUDE.md §6.5 requires: it holds no fact of
-- its own, it is written only where document_page_revision is written, and it
-- can be rebuilt from that table at any time. Nothing syncs it; step 6 will
-- index what it inserts, exactly as publishing does.
--
-- Only the immutable revision text is indexed here. Page titles and
-- attachment names change whenever somebody types, and a second copy of a
-- mutable thing is a copy that can be wrong — so those are matched directly
-- in the query (they are short, and there is no amount of them that makes
-- that slow).
CREATE VIRTUAL TABLE document_revision_text USING fts5(
    page_revision_id UNINDEXED,
    page_id          UNINDEXED,
    body,
    tokenize = 'unicode61'
);
