# Documents — polish before Word import

Version 1.0, 15 Dec 2026. Agreed with the developer from
`docs/design-review-after-step5.md` (§2, §3.1, §3.2, §3.3, §5). One round,
five parts, in this order. Step 6 (Word import) starts after it.

---

## 1. Draft snapshots — no way left to lose draft text

**The risk** (review §2): the draft is the only copy of unpublished text.
Paste the wrong thing, wait 3 s, click away — the draft is overwritten and
the editor's undo stack is gone. Word import (step 6) will make this more
likely, because it writes whole sections at once.

**What is kept.** A snapshot is a copy of a page's draft (title + content)
at a moment, with when and why:

| Taken when | Reason shown |
|---|---|
| the **first change** of an editing session — the draft *as it was before* that change (a session starts when the page is opened; it ends when the page is left) | "Before editing at 10:42" |
| before **Discard draft** | "Before discarding" |
| before **Restore** of a snapshot or of a published revision into the draft | "Before restoring" |
| before anything **overwrites a whole section** (step 6's import will use this) | "Before import" |

- No snapshot when the draft is empty (nothing to keep) or identical to the
  newest snapshot.
- Keep the **newest 5 per page**; older ones are removed when a sixth is
  written. (A housekeeping delete of the oldest snapshot is the one place a
  row may leave — see below.)
- Publishing does **not** clear snapshots; they age out normally.

**Where they are shown.** In the page's **History**, a group **"Earlier
drafts"** above the published revisions: time, reason, and the first line of
text. Each can be **viewed** (read-only, same rendering as Preview),
**compared** with the current draft (the existing Compare), and
**restored**.

**Restore** puts the snapshot's title and content into the draft — after
snapshotting the current draft ("Before restoring"), so a restore can never
lose anything either. It is ordinary draft text afterwards: autosaved, and
nothing is published.

**Data.** A new table by **the next migration**, e.g.
`document_page_draft_snapshot` — `page_id`, `title`, `content`,
`reason`, `taken_at` (UTC), plus the standard columns (`CLAUDE.md` §6.5).
Pictures in a snapshot are references to `document_image`, which is already
immutable, so no picture is copied.

**Soft delete and the "newest 5".** `CLAUDE.md` §6.4 says soft delete only.
Snapshots are local working copies, not records: they are **never
synchronised** to the other side and never part of a package. Choose one and
say which in the code and the report:
- (a) soft-delete the oldest and purge rows soft-deleted more than 30 days
  ago, or
- (b) hard-delete the oldest, with this table named in `CLAUDE.md` §6.4 as
  the one exception and the reason given.
Recommendation: **(b)** — a rolling buffer that grows forever helps nobody,
and an exception written down is better than a rule quietly bent. Ask the
developer if unsure; he has seen this paragraph.

## 2. Copy reference

Right-click a **heading** in the editor, Preview or reading view →
**Copy reference**. It puts on the clipboard:

`Safety Management Manual (SMM-01) §4.3.2`

- Document title, then the document number in brackets **if it has one**,
  then `§` and the computed number (section, or heading within it).
- Right-click on a section's **title** gives the section's own number
  (`§4.3`); on a section **row in the tree** the same.
- Collections and File documents have no numbers: their item reads
  `Copy reference` → `Circulars (CIR) — "Ballast water exchange"` (title in
  quotes). Kept short; no heading numbers.
- A brief "Copied" note in the status line.
- The text is built by one domain function, unit-tested; the menus only ask.

## 3. Reading mode

One toggle — **Reading mode** — a button in the page header and
**F11**. On: the library tree, the side panels and the toolbars are hidden;
the page text is centred with a comfortable maximum line width (about
80 characters) and slightly larger type; the header line (number, title,
revision) stays. Off: everything returns exactly as it was, including each
panel's own fold state.

- Remembered between sessions like the folds (`--data-dir` respected).
- Editing still works in reading mode for a page you may edit (autosave as
  usual); the toolbar returns while the cursor is in a table or box only if
  that is simple — otherwise reading mode is for reading and typing plain
  text, and the toolbar comes back when you leave it. Say which in the
  report.
- **Esc** leaves reading mode (when no dialog is open).
- Navigation keeps working: Ctrl+PageDown / Ctrl+PageUp go to the next /
  previous section or page without leaving reading mode.

## 4. "New document" explains the three kinds

**New ▾ → New document…** (and the empty-library invitation) opens one small
dialog instead of three bare menu items:

```
New document in 'Shipboard manuals'
( ) Manual      Chapters and sections, published together as one
                revision. For an SMS manual or a procedure manual.
( ) Collection  Pages published one at a time, each with its own
                revision. For circulars, notices, standing orders.
( ) File        A PDF, Word or other file kept under revision control.
                Not edited here.
Title [                    ]   Number [        ] (optional)
                                        [Cancel] [Create]
```

- Each kind's line is shown in the dialog, not in a tooltip.
- Create behaves exactly as the existing three actions do (a Manual opens
  on its first section, a File asks for the file).
- The three separate items may stay in the `New ▾` menu for people who know
  what they want, but they open this same dialog with that kind preselected.
- The words come from `DocumentWords` (one place).

## 5. The library tree — one deliberate pass

`DocumentLibraryTree.cpp` is 346 lines and does six jobs: filter, drops,
menus, reading the library, the trail, and repairing its own selection after
a rebuild (review §5). Before Word import lands on the same screen, decide
which of those jobs are really the tree's and move the others out — not a
line-count trim, a responsibility pass. No behaviour change; the suite
proves it. Report what moved where and why. Target: under ~300.

## 6. Tests

On temporary databases and throwaway settings (`CLAUDE.md` §10.1). Prove
first where marked.

- **Snapshots — prove first:** paste over a draft, wait for autosave, leave
  the page, come back: the previous text is recoverable from History.
  Then: each trigger writes one; empty/identical ones are skipped; only the
  newest 5 remain; restore writes "Before restoring" first; publish keeps
  them; pictures in a restored snapshot still show.
- Copy reference: manual heading, section title, tree row, document without
  a number, Collection page, File document.
- Reading mode: hides and restores exactly (including fold states);
  remembered; F11 and Esc; next/previous section.
- New document dialog: each kind creates what the old action created; menu
  items preselect the kind; wording from `DocumentWords`.
- The tree pass: existing suites unchanged.
- Full suite passes; list any changed assertion with its reason.

## 7. Finish

`CLAUDE.md` §10.2 as always: `PROJECT-STATUS.md` entry; roadmap (debt list;
the snapshot table's sync status); clean builds in `build\` and
`build-release\` with the full suite in each; redeploy `dist\` from
`build-release\` with the developer's program closed (ask if it is running);
both SHA-256s in the report; commit (spec on its own first); push.

Claude Code may then look at the result itself under `CLAUDE.md` §10.1
(its own build, `--data-dir`, never the developer's window) — say what was
run and seen.
