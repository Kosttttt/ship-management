-- 018: the control data around each document
-- (document-control-register-spec.md §7).
--
-- ISM Code §11.2 asks for valid documents at every relevant location,
-- changes approved by authorised people, and obsolete documents promptly
-- removed. Steps 1 to 3c built the writing, revising and history; this
-- migration adds what the register, the review and the distribution of a
-- document all hang on: its number, its owner, which vessels it applies to,
-- when a revision takes effect, when it is due for review, and whether it
-- has been withdrawn from use.
--
-- **Additive only.** Every statement is an ADD COLUMN or a CREATE, so
-- document_space is not rebuilt and nothing that already works can be lost
-- (§7). 016 had to rebuild that table and said why at length; this one has
-- no such reason, and a migration that touches less is a migration that can
-- break less.

-- ---------------------------------------------------------------------------
-- 1. The document's own control data (§3.1, §6)
-- ---------------------------------------------------------------------------

-- Free text, stored as typed (§2): the company's numbering scheme is
-- inconsistent, so no format is enforced and no uniqueness is checked.
-- A program that refused "SMS-DM-02" because another document already had
-- it would be a program the office works around.
ALTER TABLE document_space ADD COLUMN document_number TEXT;

-- The owning department, from the DOCUMENT_DEPARTMENT list (§4). Nullable:
-- every document that already exists has none, and the office fills them in
-- as it goes rather than in one sitting.
ALTER TABLE document_space
    ADD COLUMN owner_department_id TEXT REFERENCES lookup_item (id);

-- Which vessels this document applies to (§5): 'ALL', 'TYPES' or 'VESSELS'.
-- The named types and vessels are rows in document_applies_to below; this
-- column says which of the three readings applies, because "no rows" would
-- otherwise mean both "all of them" and "none chosen yet".
--
-- DEFAULT 'ALL' fills in every existing row, which is the right reading of a
-- company manual written before anybody asked the question.
ALTER TABLE document_space
    ADD COLUMN applies_to TEXT NOT NULL DEFAULT 'ALL'
    CHECK (applies_to IN ('ALL', 'TYPES', 'VESSELS'));

-- Months between reviews (§3.6). NULL = no periodic review, which is the
-- honest answer for a drawing.
ALTER TABLE document_space ADD COLUMN review_interval_months INTEGER;

-- **Rev 0** (§6): the number the document's first revision gets. 0 for every
-- document created from now on; the DEFAULT 1 here is what keeps existing
-- history as it is, because those documents started at Rev 1 and
-- renumbering a published record is not something this program may do.
ALTER TABLE document_space
    ADD COLUMN first_revision_number INTEGER NOT NULL DEFAULT 1;

-- Archived: withdrawn from use, kept as a record (§3.5). An act somebody
-- performed, which is why it is stored while Draft and Published are
-- computed (CLAUDE.md §6.7). NULL = not archived.
ALTER TABLE document_space ADD COLUMN archived_at TEXT;
ALTER TABLE document_space ADD COLUMN archived_reason TEXT;

-- ---------------------------------------------------------------------------
-- 2. Applies to — the named types and vessels (§5, §7)
-- ---------------------------------------------------------------------------
--
-- One row per ticked type or vessel, with exactly one of the two set. A
-- CHECK says so rather than a comment, because a row with both set would be
-- read by whichever query asked first.
--
-- No foreign key to vessel, for the same reason document_space.vessel_id has
-- none: rows arrive from the other side of a future sync before their vessel
-- does.
--
-- Replaced as a set when the properties are saved: the old rows are soft
-- deleted and the new ones written in one transaction (§7), so the document
-- never has half of two answers.
CREATE TABLE document_applies_to (
    id             TEXT PRIMARY KEY NOT NULL,
    document_id    TEXT NOT NULL,

    vessel_type_id TEXT,
    vessel_id      TEXT,

    created_at     TEXT NOT NULL,
    created_by     TEXT NOT NULL,
    updated_at     TEXT NOT NULL,
    updated_by     TEXT NOT NULL,
    is_deleted     INTEGER NOT NULL DEFAULT 0,
    origin_node    TEXT NOT NULL,
    revision       INTEGER NOT NULL DEFAULT 1,

    FOREIGN KEY (document_id) REFERENCES document_space (id),
    FOREIGN KEY (vessel_type_id) REFERENCES lookup_item (id),

    CHECK ((vessel_type_id IS NULL) <> (vessel_id IS NULL))
);

CREATE INDEX idx_document_applies_to_document
    ON document_applies_to (document_id, is_deleted);

-- ---------------------------------------------------------------------------
-- 3. The revision line (§3.2)
-- ---------------------------------------------------------------------------
--
-- Change type and effective date, on both revision tables because both are
-- revisions of a controlled document: a manual's whole-manual revision and a
-- Collection page's own.
--
-- **Nullable in the schema, required by the service.** Every revision
-- already published has neither, and inventing a change type for it would be
-- putting words in the office's mouth; those are shown as "—". Every new
-- revision must carry both, which DocumentPublisher and DocumentFilePublisher
-- enforce — in the service, so a second dialog cannot forget (§8).
ALTER TABLE document_space_revision
    ADD COLUMN change_type_id TEXT REFERENCES lookup_item (id);

-- A calendar date, YYYY-MM-DD, timezone-free (CLAUDE.md §6.3): the day a
-- revision takes effect on board is a date, not an instant. May be in the
-- future.
ALTER TABLE document_space_revision ADD COLUMN effective_date TEXT;

ALTER TABLE document_page_revision
    ADD COLUMN change_type_id TEXT REFERENCES lookup_item (id);

ALTER TABLE document_page_revision ADD COLUMN effective_date TEXT;

-- ---------------------------------------------------------------------------
-- 4. Reviews that found no change needed (§3.6)
-- ---------------------------------------------------------------------------
--
-- A review that *does* find a change needed is simply a new revision, so
-- there is nothing to record here for it. This table is for the other case,
-- which is the common one and which would otherwise leave a document looking
-- overdue for ever.
CREATE TABLE document_review (
    id          TEXT PRIMARY KEY NOT NULL,
    document_id TEXT NOT NULL,

    -- YYYY-MM-DD (CLAUDE.md §6.3).
    reviewed_on TEXT NOT NULL,
    note        TEXT,

    created_at  TEXT NOT NULL,
    created_by  TEXT NOT NULL,
    updated_at  TEXT NOT NULL,
    updated_by  TEXT NOT NULL,
    is_deleted  INTEGER NOT NULL DEFAULT 0,
    origin_node TEXT NOT NULL,
    revision    INTEGER NOT NULL DEFAULT 1,

    FOREIGN KEY (document_id) REFERENCES document_space (id)
);

CREATE INDEX idx_document_review_document
    ON document_review (document_id, is_deleted, reviewed_on);
