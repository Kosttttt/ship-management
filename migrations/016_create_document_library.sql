-- MIGRATION-MODE: TABLE-REBUILD
--
-- 016: the library — folders, three kinds of document, and File documents'
-- versions (document-library-spec.md §3).
--
-- Marked for the table-rebuild mode on the first line above, because
-- document_space has to be rebuilt and two tables point at it
-- (document_page, document_space_revision). Migration 011 rebuilt the
-- certificate table on the ordinary one-transaction path and was right to:
-- nothing references certificate. Here, dropping a referenced table with
-- foreign keys on fails outright — MigrationRunner's own test
-- plainModeCannotDropAReferencedTable proves it — so this file asks for
-- SQLite's documented procedure instead: foreign keys off *before* the
-- transaction, PRAGMA foreign_key_check clean *before* the commit, foreign
-- keys back on afterwards. See core/MigrationApplier.
--
-- **The table named document_space now holds documents**, of three kinds:
-- Manual, Collection and File. The word "space" has gone from the screen
-- (§2), but renaming the table would mean rewriting every query, every
-- repository and every test in the module for no change in behaviour, and a
-- migration that moves a referenced table twice is a migration with twice
-- the chance of losing something. CLAUDE.md §5 records the same decision.
--
-- The statements are in a deliberate order. Each table exists before anything
-- that names it in a FOREIGN KEY clause, so at no point does the schema hold
-- a reference to a table that is not there — which is a state ALTER TABLE
-- ... RENAME TO has to re-parse the whole schema through.

-- ---------------------------------------------------------------------------
-- 1. The standard vessel folder structure (§2, §3)
-- ---------------------------------------------------------------------------
--
-- A table of its own, rather than document_folder rows carrying a flag that
-- marks them as the standard.
--
-- The reason is that the standard structure is a **template**, not a folder
-- anybody opens. Keeping it in document_folder would mean every read of the
-- Company library — the tree, the move-to list, the delete-when-empty check —
-- had to remember to exclude it, and the one that forgot would show the
-- template to the user as though it were a real folder. One table with two
-- meanings is exactly the shape that leaks.
--
-- Office only (§4). A vessel installation will receive these rows from the
-- office by package in step 6; until then its table is simply empty, and
-- Apply standard folders has nothing to add, which is the correct behaviour
-- on a ship rather than a special case to write.
CREATE TABLE document_standard_folder (
    id          TEXT PRIMARY KEY NOT NULL,

    -- NULL = top of the standard structure. Nested to any depth, like the
    -- real folders it is a template for.
    parent_id   TEXT,

    name        TEXT NOT NULL,
    position    INTEGER NOT NULL DEFAULT 0,

    created_at  TEXT NOT NULL,
    created_by  TEXT NOT NULL,
    updated_at  TEXT NOT NULL,
    updated_by  TEXT NOT NULL,
    is_deleted  INTEGER NOT NULL DEFAULT 0,
    origin_node TEXT NOT NULL,
    revision    INTEGER NOT NULL DEFAULT 1,

    FOREIGN KEY (parent_id) REFERENCES document_standard_folder (id)
);

-- No rows are seeded here. The default structure the developer described in
-- §1 is created by DocumentStandardFolders at first use instead, where the
-- installation's own node id is known — a row written by a migration would
-- have to invent an origin_node, and origin_node is what a future sync reads
-- to decide who owns a row (CLAUDE.md §6.5).

-- ---------------------------------------------------------------------------
-- 2. Folders (§3)
-- ---------------------------------------------------------------------------
CREATE TABLE document_folder (
    id                 TEXT PRIMARY KEY NOT NULL,

    -- **Which library this folder is in.** NULL = the Company library;
    -- otherwise that vessel's library (§2).
    --
    -- No foreign key to vessel, for the same reason certificate.vessel_id and
    -- document_space.vessel_id have none: rows arrive from the other side of
    -- a future sync before their vessel does.
    vessel_id          TEXT,

    -- NULL = the top level of its library. A folder's parent is always in the
    -- same library; nothing here enforces that, because a CHECK cannot see
    -- another row — DocumentFolderRepository refuses it instead, and its
    -- "a folder cannot move under itself" check is in the same place.
    parent_id          TEXT,

    name               TEXT NOT NULL,

    -- Order among its siblings, so a library reads the way the office
    -- arranged it rather than alphabetically by accident.
    position           INTEGER NOT NULL DEFAULT 0,

    -- Set on a vessel folder that was created from the standard structure,
    -- naming the standard folder it came from. **This is what makes Apply
    -- standard folders idempotent** (§2): "has this library already got the
    -- folder for that standard row?" is a question about a key, not about
    -- whether two names happen to match after somebody renamed one.
    --
    -- NULL on a Company folder and on a folder a vessel made for itself.
    standard_folder_id TEXT,

    created_at         TEXT NOT NULL,
    created_by         TEXT NOT NULL,
    updated_at         TEXT NOT NULL,
    updated_by         TEXT NOT NULL,
    is_deleted         INTEGER NOT NULL DEFAULT 0,
    origin_node        TEXT NOT NULL,
    revision           INTEGER NOT NULL DEFAULT 1,

    FOREIGN KEY (parent_id) REFERENCES document_folder (id),
    FOREIGN KEY (standard_folder_id) REFERENCES document_standard_folder (id)
);

-- Every read of a library is "this library's folders, by parent and
-- position". vessel_id first because it is what picks the library, and the
-- Company library's rows have it NULL — which an index covers like any other
-- value.
CREATE INDEX idx_document_folder_library
    ON document_folder (vessel_id, is_deleted, parent_id, position);

-- "Which folder in this library came from that standard row", for Apply.
CREATE INDEX idx_document_folder_standard
    ON document_folder (standard_folder_id, vessel_id);

-- ---------------------------------------------------------------------------
-- 3. document_space rebuilt (§3) — now the documents table
-- ---------------------------------------------------------------------------
--
-- Three changes, and nothing else:
--
--   * kind accepts FILE as well as MANUAL and COLLECTION;
--   * vessel_id **loses its UNIQUE**. It used to mean "this vessel's one
--     automatic space", and the constraint was what made creating them twice
--     harmless. It now means "which library", and a vessel library holds as
--     many documents as the ship needs;
--   * folder_id says which folder the document is in, NULL meaning the top
--     level of its library.
--
-- The column list is otherwise identical to 014's, in the same order, with
-- folder_id added at the end — so a column read positionally anywhere in the
-- module still reads the same thing.
CREATE TABLE document_space_new (
    id          TEXT PRIMARY KEY NOT NULL,

    name        TEXT NOT NULL,

    -- MANUAL: the whole document gets Rev N, covering every page changed
    -- since Rev N-1 — ISM document control.
    -- COLLECTION: each page is published on its own.
    -- FILE: one file with versions, published with a note and an optional
    -- revision label (§2). Its bytes are in document_file_version below; it
    -- has no pages.
    kind        TEXT NOT NULL CHECK (kind IN ('MANUAL', 'COLLECTION', 'FILE')),

    -- Which library (§2): NULL = the Company library, otherwise that
    -- vessel's. **No UNIQUE any more** — that is the point of this rebuild.
    vessel_id   TEXT,

    description TEXT,

    position    INTEGER NOT NULL DEFAULT 0,

    created_at  TEXT NOT NULL,
    created_by  TEXT NOT NULL,
    updated_at  TEXT NOT NULL,
    updated_by  TEXT NOT NULL,
    is_deleted  INTEGER NOT NULL DEFAULT 0,
    origin_node TEXT NOT NULL,
    revision    INTEGER NOT NULL DEFAULT 1,

    -- NULL = the top level of its library, which is where §3.2 puts every
    -- document that existed before this migration.
    folder_id   TEXT,

    FOREIGN KEY (folder_id) REFERENCES document_folder (id)
);

-- §3.2, the whole of the data move. Every column named explicitly on both
-- sides, so this cannot silently depend on the two tables declaring them in
-- the same order.
--
-- folder_id is left NULL, which means "top level of its library" — and
-- because vessel_id already says which library a row is in, that is exactly
-- what §3.2 asks for: company documents at the top of the Company library,
-- and each vessel's at the top of that vessel's library. Vessel spaces are
-- already COLLECTION (DocumentVesselSpaces only ever wrote that code), so
-- "they become Collection documents" needs no rewriting either — only
-- preserving, which naming kind on both sides does.
--
-- is_deleted is copied too: a deleted space stays deleted (CLAUDE.md §6.4),
-- and so does the audit trail of who deleted it.
INSERT INTO document_space_new (
    id, name, kind, vessel_id, description, position,
    created_at, created_by, updated_at, updated_by, is_deleted,
    origin_node, revision, folder_id
)
SELECT
    id, name, kind, vessel_id, description, position,
    created_at, created_by, updated_at, updated_by, is_deleted,
    origin_node, revision, NULL
FROM document_space;

DROP TABLE document_space;

ALTER TABLE document_space_new RENAME TO document_space;

-- ---------------------------------------------------------------------------
-- 4. File documents' versions (§3)
-- ---------------------------------------------------------------------------
--
-- Deliberately the same shape as 015's document_attachment_version, because
-- it is the same thing: an immutable row holding one file's bytes, its size
-- written beside them rather than counted out of a 25 MB blob, and the name
-- it had on the computer it came from so that Open and Save as… can write it
-- back out under that name.
--
-- **Immutable.** Uploading a new version writes another row and never touches
-- this one, which is what lets Rev 2 of an approved plan still hand out the
-- file Rev 2 was approved with.
--
-- A File document has no pages, so a version hangs off the document itself.
CREATE TABLE document_file_version (
    id                 TEXT PRIMARY KEY NOT NULL,
    space_id           TEXT NOT NULL,

    -- v1, v2, v3 … counting from 1 within the document, never reused.
    sequence           INTEGER NOT NULL,

    data               BLOB NOT NULL,
    size_bytes         INTEGER NOT NULL,
    mime_type          TEXT,
    original_file_name TEXT NOT NULL,

    -- The office's own words for this revision: "Rev 3 — approved DNV 12 May
    -- 2024" (§2). Optional, and free text on purpose: what a class society
    -- writes on an approved plan is not something this program gets to
    -- format.
    --
    -- Carried on the version rather than on the revision below, because it
    -- describes the file that was approved, and an uploaded version already
    -- has it before anybody publishes.
    label              TEXT,

    note               TEXT,

    created_at         TEXT NOT NULL,
    created_by         TEXT NOT NULL,
    updated_at         TEXT NOT NULL,
    updated_by         TEXT NOT NULL,
    is_deleted         INTEGER NOT NULL DEFAULT 0,
    origin_node        TEXT NOT NULL,
    revision           INTEGER NOT NULL DEFAULT 1,

    FOREIGN KEY (space_id) REFERENCES document_space (id),
    UNIQUE (space_id, sequence)
);

CREATE INDEX idx_document_file_version_space
    ON document_file_version (space_id, is_deleted, sequence);

-- Which version a File document's published revision is (§3).
--
-- Reusing document_space_revision rather than inventing a second revisions
-- table is the point: that table already numbers revisions within a document
-- and carries the note, so History and Revisions… read what they already
-- read, and a File document's "Rev 3" is counted the same way a manual's is.
--
-- NULL for a Manual's revision, which covers a set of pages rather than one
-- file. Added as a nullable column with a REFERENCES clause, which is the
-- only form of it SQLite's ALTER TABLE ADD COLUMN allows — and the only one
-- that would be right, since every revision already in the table is a
-- manual's.
--
-- **The current version of a File document is the one its latest revision
-- names**; versions uploaded since are pending, exactly as an attachment's
-- are (015). Nothing stores "is current" — that would be a second answer,
-- free to disagree with the first (CLAUDE.md §6.7).
ALTER TABLE document_space_revision
    ADD COLUMN file_version_id TEXT REFERENCES document_file_version (id);
