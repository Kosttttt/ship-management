-- 019: earlier copies of a page's draft
-- (documents-polish-before-import-spec.md §1).
--
-- Why this table exists. Published text has been safe since step 2: every
-- revision is kept in document_page_revision, and History can compare and
-- restore them. Draft text had no such thing. Autosave writes the draft
-- three seconds after the last change, and the editor's undo stack dies
-- with the editor, so pasting the wrong thing over a section and clicking
-- away destroyed the previous text with no way back. Step 6's Word import
-- makes that likelier still: it writes whole sections at once.
--
-- A snapshot is a copy of one page's draft — its title and its content — at
-- a moment, with when it was taken and why.
CREATE TABLE document_page_draft_snapshot (
    id           TEXT PRIMARY KEY,

    page_id      TEXT NOT NULL REFERENCES document_page (id),

    -- The draft as it was. Both together, because a title and its body are
    -- one edit, exactly as document_page stores them.
    title        TEXT NOT NULL DEFAULT '',
    content      TEXT NOT NULL DEFAULT '',

    -- Why it was taken, shown to the reader as "Before editing at 10:42",
    -- "Before discarding", "Before restoring", "Before import". Stored as a
    -- code rather than the sentence: the sentence is the UI's to word and to
    -- translate, and it carries a time that belongs in taken_at.
    reason       TEXT NOT NULL,

    -- ISO-8601 UTC, like every other instant in this schema (CLAUDE.md §6.2).
    -- Separate from created_at, which is the row's own audit column: these
    -- happen to be the same value today, and a later housekeeping pass that
    -- rewrites a row must not be able to move the moment the reader is shown.
    taken_at     TEXT NOT NULL,

    -- The standard columns (CLAUDE.md §6.5).
    created_at   TEXT NOT NULL,
    created_by   TEXT NOT NULL,
    updated_at   TEXT NOT NULL,
    updated_by   TEXT NOT NULL,
    is_deleted   INTEGER NOT NULL DEFAULT 0,
    origin_node  TEXT NOT NULL,
    revision     INTEGER NOT NULL DEFAULT 1,

    CHECK (reason IN ('BEFORE_EDITING', 'BEFORE_DISCARDING', 'BEFORE_RESTORING',
                      'BEFORE_IMPORT'))
);

-- The one query this table serves: the newest few for one page. Also what
-- the rolling delete of the oldest walks.
CREATE INDEX idx_draft_snapshot_page ON document_page_draft_snapshot (page_id, taken_at DESC);

-- **Pictures are not copied.** A snapshot's content refers to rows in
-- document_image by id, and those rows are never rewritten once written, so
-- a picture in a restored snapshot still shows. Copying the bytes per
-- snapshot would multiply every pasted photograph by five.
