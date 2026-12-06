-- 017: the editable short lists, and the vessel's type
-- (document-control-register-spec.md §4, §7).
--
-- **One generic table, not three identical ones.** Vessel types, owner
-- departments and change types are the same shape — a name, an order, and a
-- "no longer offered" mark — and three tables would be three repositories,
-- three sets of tests and three migrations the next time a module wants a
-- list of its own. `list_key` is free text for exactly that reason: a later
-- module adds its list by writing rows, not by writing a migration.
--
-- **Core owns it** (CLAUDE.md §5) because the vessel record is core and the
-- vessel type belongs on it. Modules use it through a small core repository;
-- a module never reaches into another module's tables, and here it does not
-- have to.
--
-- Nothing is seeded here. The defaults §4 lists are written by
-- LookupItemRepository::ensureSeeded() into an **empty list only**, the same
-- way DocumentStandardFolders works and for the same two reasons: a row
-- written by a migration would have to invent an origin_node, which is what
-- a future sync reads to decide who owns a row (CLAUDE.md §6.5), and the
-- office's own edits must never be overwritten by a later start-up.
--
-- Additive only: one new table and one new column, so no table rebuild and
-- no risk to what is already there (§7).

CREATE TABLE lookup_item (
    id          TEXT PRIMARY KEY NOT NULL,

    -- Which list this row belongs to: 'VESSEL_TYPE',
    -- 'DOCUMENT_DEPARTMENT', 'DOCUMENT_CHANGE_TYPE' today. Deliberately
    -- free text with no CHECK — a CHECK would be a migration every time a
    -- module adds a list, which is the thing this table exists to avoid.
    list_key    TEXT NOT NULL,

    name        TEXT NOT NULL,

    -- The order the office arranged it in, which is the order it is offered
    -- in. Not alphabetical: "Content" belongs before "Editorial" because it
    -- is the common answer, not because of its first letter.
    position    INTEGER NOT NULL DEFAULT 0,

    -- **Retired, not deleted** (§4): NULL means in use. A retired entry
    -- stays on every document that already names it and is no longer
    -- offered for a new choice. Soft delete would be wrong here — a row
    -- nobody may choose any more is not a row nobody ever chose.
    retired_at  TEXT,

    created_at  TEXT NOT NULL,
    created_by  TEXT NOT NULL,
    updated_at  TEXT NOT NULL,
    updated_by  TEXT NOT NULL,
    is_deleted  INTEGER NOT NULL DEFAULT 0,
    origin_node TEXT NOT NULL,
    revision    INTEGER NOT NULL DEFAULT 1
);

-- Every read is "this list, in order, in use or not".
CREATE INDEX idx_lookup_item_list
    ON lookup_item (list_key, is_deleted, position);

-- The vessel's type (§4), which is what "applies to: vessel types" matches
-- against. Nullable, and NULL on every vessel that already exists: the
-- developer fills it in once per ship, and until then that vessel matches
-- only "All vessels" and "named vessels" (§5).
ALTER TABLE vessel
    ADD COLUMN vessel_type_id TEXT REFERENCES lookup_item (id);
