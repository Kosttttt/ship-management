-- 020: the "survey window closing" threshold (certificate-updates-spec.md §3).
--
-- Why. An intermediate survey window is open for eighteen months and an
-- annual one for six. Until now every certificate inside one of those windows
-- counted as "needs attention", so the attention line, the sidebar badge and
-- the category marks were permanently full and had stopped meaning anything.
--
-- The decision (developer, 16 Dec 2026) is that an open window is still
-- coloured in the list and still reads "Survey Due", but only counts as
-- needing attention in its last N days. This is N, and 30 days is the
-- starting value the developer chose.
--
-- It joins the other three thresholds as a column of the single app_setting
-- row rather than becoming a table of its own: it is the same kind of value,
-- edited on the same Settings tab, read in the same breath (CLAUDE.md §5 —
-- core owns app_setting).
--
-- Migration 006 is not edited and never can be: installed copies have
-- already run it (CLAUDE.md §6.6).

-- NOT NULL with a default, which is what lets SQLite add the column to a
-- table that already has rows in it.
--
-- The CHECK is column-level and mentions only this column, because that is
-- the only kind SQLite's ALTER TABLE ADD COLUMN accepts. The second rule —
-- that this must not exceed the due-soon threshold — compares two columns and
-- so cannot be expressed here without rebuilding the whole table for a number
-- with a sensible default. AppSettingRepository::validate() is the gate for
-- it, the same place the "strictly increasing" rule is already enforced
-- before any write reaches the database, and the Alerts tab refuses to offer
-- Save until it holds.
ALTER TABLE app_setting
    ADD COLUMN survey_closing_days INTEGER NOT NULL DEFAULT 30
    CHECK (survey_closing_days > 0);
