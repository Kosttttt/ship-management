# Documents — the library: folders, document kinds, side panels

Version 1.0. Decided with the developer after using steps 1–3 and the new
layout. Comes **before** step 4 (links, templates): it changes how the
module is organised, and links should point into the final shape.

---

## 1. Why

"Spaces" were one flat list, each one both a folder and a manual. The
developer's real library is nested and mixed:

```
Company library                         Vessel library (vessel chosen)
📁 SMS                                  📁 Shipboard manuals
  📁 Office                                  📄 Ballast Water Management Plan
     📘 00 SQ Manual                         📄 EU MRV Monitoring Plan
     📘 Deck Manual                          📄 Garbage Management Plan
     📘 Safety Manual                        📄 SOPEP
     📘 MLC Manual                      📁 Drawings
     📘 Engine Manual                     📁 General
  📁 Circulars                                📄 General Arrangement
     🗂 Circulars 2026                    📁 Hull
                                              📄 Midship Section
                                          📁 Engine
```

## 2. The model — decided with the developer

- **Two kinds of library:** the **Company** library, and **one library per
  vessel**.
- **Folders**, nested to any depth, only organise. No revisions.
- **Documents** inside folders (or at a library's top level), each with
  its **own** revision numbering, of three kinds:
  - **Manual** — written in the program, chapters/sections, whole-manual
    revisions (exactly what a Manual space is today).
  - **Collection** — pages published one by one (exactly what a
    Collection space is today).
  - **File — new** — one file with versions: approved plans (SOPEP, BWM
    plan, EU MRV plan), drawings, any external PDF/Word. A new version is
    uploaded, then **published** with a note and an optional revision label
    ("Rev 3 — approved DNV 12 May 2024"); every version is kept; only the
    published one is current. Same 25 MB per file limit as attachments.
- **Standard vessel folders:** the office defines one folder structure
  (e.g. Shipboard manuals; Drawings › General / Hull / Engine). Every
  vessel library starts with it — new vessels automatically, existing ones
  with one **Apply standard folders** button that **adds missing folders
  only**, never moves, renames or deletes anything. A vessel library can
  still have extra folders of its own.

**Words on screen:** Library, Folder, Document (Manual / Collection /
File). The word "space" disappears from the screen. Internally the table
`document_space` keeps its name — it now holds documents; say so in the
migration and in `CLAUDE.md` §5 — rather than renaming tables across the
module for no change in behaviour.

## 3. Data

- **New `document_folder`**: `vessel_id` (NULL = Company library; else
  that vessel's library), `parent_id` (NULL = top of its library), `name`,
  `position`, `standard_folder_id` (set on a vessel folder created from the
  standard structure — what makes Apply idempotent), audit/sync columns.
- **Standard structure:** its folders are stored once (Claude Code's call
  how — e.g. `document_folder` rows with a scope that marks them as the
  standard, or a small table of their own); state the choice.
- **`document_space` rebuilt** (a new migration):
  - `kind` CHECK widened to `MANUAL`, `COLLECTION`, `FILE`;
  - `vessel_id` **loses its UNIQUE** — it now means "which library", and a
    vessel library has many documents;
  - new `folder_id` (NULL = top level of its library).
- **File documents' versions:** Claude Code's design, reusing what exists
  where it fits — the immutable file storage from attachments, and
  `document_space_revision` for the published revision numbers — so
  History and Revisions… work for File documents the same way.

### 3.1 The rebuild must be done the SQLite way

Other tables point at `document_space` (`document_page`,
`document_space_revision`), so the certificate-table rebuild of migration
011 isn't enough: dropping a referenced table with foreign keys on fails
or breaks references. Follow SQLite's documented procedure for altering a
table that other tables reference: foreign keys off **before** the
transaction (`PRAGMA foreign_keys` is ignored inside one), rebuild,
`PRAGMA foreign_key_check` must return **no rows** before commit, foreign
keys back on. `MigrationRunner` wraps every migration in a transaction, so
it needs a way to run a marked migration like this — a small, tested
addition to `core/MigrationRunner`, not a one-off in the documents module.

### 3.2 Existing data — nothing lost

- Company spaces → documents of the same kind at the **top of the Company
  library**, same names, all pages and revisions intact.
- Each vessel's automatic space → a **Collection** document at the **top of
  that vessel's library**, same name and pages.
- Automatic vessel spaces are no longer created; the standard folders take
  their place.

Test the migration on a copy of a database that has 014/015 data in it —
pages, revisions, attachments, a withdrawn page — and prove every row is
still there and still linked afterwards.

## 4. Who may change what

- **Company library:** office only; read-only on a vessel.
- **Vessel library:** the office may edit any vessel's; a vessel only its
  own; a vessel never sees another vessel's library.
- **Standard vessel folders:** office only. (A vessel installation will
  receive them from the office by package in step 6.)
- Enforced in the repository, as before.

## 5. The screen — three columns

```
[Documents ▾]          ⚠ 90 certificates need attention · 4 vessels ▾      🔍 Search…
┌──────────────────────┬────────────────────────────────────────┬──────────────────┐
│ Library [Company   ▾]│ [Edit] [History] [Publish revision…] … │ ATTACHMENTS (2) ◂│
│ 📁 SMS               │ SMS › Office › Deck Manual › 2.1        │ SM 73.docx   v2  │
│  📁 Office           │ Deck Manual · Rev 5 · 02 Dec 2026       │  new version     │
│   📘 Deck Manual     │                                        │ scope.csv    v1  │
│    ▾ Chapter 2       │   the page — full height               │                  │
│       2.1  ●         │                                        │ [Add] [⋯]        │
│◂                     │                                        │                  │
└──────────────────────┴────────────────────────────────────────┴──────────────────┘
```

- **Left — the library tree:** a **Library** drop-down (Company, then each
  vessel the installation may see), and one tree: folders → documents →
  chapters/sections of a Manual or pages of a Collection. Icons for
  folder / Manual / Collection / File. **Right-click** gives what applies:
  on a folder — New folder, New document (Manual / Collection / File),
  Rename, Move to…, Delete (empty folders only; say why otherwise); on a
  document — Rename, Move to folder…, Delete; on a page — as today. Office
  only on the Company library: **Standard vessel folders…** (edit the
  structure) and, on a vessel library, **Apply standard folders**.
- **Middle — what's selected:** a page (as today); a **File document** —
  its current version (name, label, date, note), **Open**, **Save as…**,
  **Upload new version…**, **Publish…**, **History** (all versions); a
  folder — just its name and what's in it.
- **Right — attachments** as a compact list (name, version, mark), with
  Add and a `[⋯]` / right-click menu for the rest. Hidden for a File
  document (it *is* the file) and for folders.
- **Both side panels fold** with one click (◂ / ▸) so a page can use the
  full width, and the fold state and widths are remembered.
- The vessel selector at the top stays hidden on Documents — the Library
  drop-down chooses the vessel.
- Search covers both libraries this installation can see, as today.

## 6. Tests

- Migration (§3.1, §3.2): runs with the foreign-key procedure; on a
  database with real 014/015 rows everything survives and still links;
  `foreign_key_check` clean; a forced violation makes the migration fail
  and roll back cleanly.
- `MigrationRunner`'s new mode: tested on its own with a small throwaway
  migration.
- Folders: create nested; move; a folder can't move under itself; delete
  only when empty; Company folders refused on a vessel.
- Documents: create each kind in a folder; move between folders; each
  keeps its own revision numbering.
- File documents: upload → pending, publish with note/label → current;
  older versions kept and listed; 25 MB limit; Open / Save as; refused on
  a read-only library.
- Standard folders: a new vessel library gets them; Apply on an existing
  library adds only missing ones, twice in a row adds nothing the second
  time, never moves or deletes a folder; office only.
- Side panels: fold state and widths restored after a restart (throwaway
  settings file).
- Existing step 1–3 suites keep passing; list any changed assertion with
  its reason.

Follow `CLAUDE.md` §9. Write the `PROJECT-STATUS.md` entry, clean Debug
and Release rebuild, redeploy `dist\`, commit, push.
