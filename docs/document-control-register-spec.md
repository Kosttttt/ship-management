# Documents step 4 — the document control register

Version 1.0. Decided with the developer on 4 Dec 2026, after comparing the
module with what ISM Code §11 and auditors actually ask for. **Replaces the old
step 4 (links + templates)**, which moves later (§10).

---

## 1. Why

ISM Code §11.2 asks for three things: valid documents at every relevant
location, changes approved by authorised people, obsolete documents promptly
removed. Steps 1–3c built the writing, revising and history. What is missing
is the **control data around each document**: its number, owner, which
vessels it applies to, when it takes effect, when it is due for review, and a
clear "this revision is no longer valid" mark. Every later step hangs on this:
approval (step 5) moves a status, distribution (step 7) sends a revision to the
vessels it applies to, acknowledgement is against a revision.

This step needs **no sign-in and no sync**.

## 2. Decided with the developer

| Question | Decision |
|---|---|
| Document number | **Free text**, stored as typed. No enforced format, no uniqueness check (the company's scheme is inconsistent). |
| Owner | A **department**, from an editable list (§4). |
| Applies to | **All vessels**, **vessel types**, or **named vessels** (§5). Needs a vessel type on the vessel record. |
| First issue | **Rev 0** for every document created from now on (§6). |
| Change type | **Required** on every new revision, from an editable list (§4). |
| Review interval | **Per document**, in months; empty = no periodic review. |
| Identity | Not in this step. People and sign-in come in step 5, before roles (decided). |

## 3. What the office sees

### 3.1 Document properties

A **Properties…** dialog for a Manual, Collection or File document — from
`⋯`, the right-click menu, and a button in the middle column when a document
is selected. Also offered (optional fields) in the New Manual / Collection /
File dialogs.

```
Document number   [ SMS-DM-02            ]
Title             [ Deck Manual          ]   (the existing name)
Owner department  [ Deck               ▾ ]
Applies to        (•) All vessels
                  ( ) Vessel types  [x] Bulk carrier [ ] Oil tanker …
                  ( ) Vessels       [x] V TRE [ ] V UNO …
Review every      [ 24 ] months   (empty = no periodic review)
```

"Applies to" is shown only for **Company library** documents. A vessel
library document applies to its own vessel by definition.

Who may edit: the same rule as editing the document (`DocumentLibraryScope`).

### 3.2 The revision line, and publishing

Every publish dialog (Manual **Publish revision…**, Collection page
**Publish…**, File **Publish…**) gains two fields:

- **Change type** — required, from the list (Content / Editorial /
  Formatting / Regulatory by default). Publish stays disabled until chosen.
- **Effective date** — a date, defaulting to today. May be in the future.

The dialog says the number it will create: **"This will be Rev 0."** for a
first issue.

What a revision line shows everywhere (page header, overview, file view):
`Rev 3 · Content · effective 15 Mar 2027`. A future effective date is shown as
**"takes effect 15 Mar 2027"**.

*In this step the effective date is information only:* the latest published
revision is current from the moment it is published, as today. What a vessel
does with a not-yet-effective revision is decided with distribution (step 7).

### 3.3 Status

Computed, never stored (`CLAUDE.md` §6.7) — except Archived, which is an act
someone performed.

| Status | Meaning | How it is known |
|---|---|---|
| **Draft** | never published | no revision exists |
| **Published** | in force | has a current revision, not archived |
| **Archived** | withdrawn from use, kept as a record | `archived_at` set (§3.5) |

A **revision** is either **Current** (the latest) or **Superseded**.
"Has unpublished changes" stays as it is (`DocumentPageStatus`).
"Under review" and "Approved" arrive with step 5.

### 3.4 Superseded revisions are marked

- History, Revisions… and the File document's History list mark every older
  revision **"Superseded by Rev N · date"**.
- Opening an old revision (page or file view) shows a red bar:
  **"SUPERSEDED — this is not the current revision. Current: Rev N."**
- Open / Save as… of an old File version still works (an auditor may ask for
  it) but the saved file name gets `-SUPERSEDED` before the extension.

### 3.5 Archive

`⋯ → Archive document…` (office for company documents; whoever may edit,
for vessel library documents). Asks for a reason. An archived document:
- is read-only, greyed in the tree with an "Archived" mark;
- is hidden from the tree unless **⋯ → Show archived** is ticked (remembered);
- is kept with all its revisions — archiving is not deletion;
- can be restored with **Unarchive** (same people).

Delete keeps working as today (soft delete) for documents created by mistake.

### 3.6 Review

- **Next review due** = the later of (latest revision's effective date,
  latest recorded review) **+ review interval**. Computed.
- **⋯ → Record review…** — a review that found **no change needed**: date
  (default today) and a note. Stored in `document_review` (§7). A review that
  finds a change needed is simply a new revision.
- Due within 30 days → amber; overdue → red, on the overview and in the
  register. 30 is a constant for now; an `app_setting` later if wanted.
- **Alerts:** the Documents module's `alertProviders()` reports overdue and
  due-soon reviews. Vessel library documents count against their vessel.
  Company documents have no vessel — **if `AlertProvider` cannot express a
  company-wide count without changing `app/`**, do not change it in this
  round: show the count inside Documents (§3.7, a "Reviews due (n)" button)
  and propose the interface change in the report.

### 3.7 The register

A **Register** button beside `New ▾` and `⋯` replaces the middle column with
a table of every document in the selected library (archived only when
"Show archived" is ticked):

`No. · Title · Kind · Rev · Effective · Change type · Owner · Applies to ·
Next review · Status`

- Sortable by any column; a filter row for Kind, Owner, Status,
  "Review due", and a text box matching number and title.
- Double-click opens the document.
- **Export CSV…** (the existing `core/CsvFile`). PDF of the register is part
  of step 6 (printed output).
- This is the "list of controlled documents" Port State Control compares
  with what is on board.

### 3.8 Search

The existing search also matches **document number**, and its results show
the number before the title. The metadata filters live in the register
(§3.7) rather than in the search panel.

## 4. Editable lists

Three short lists, each: add, rename, move up/down, **retire** (not delete).
A retired entry stays on everything that already uses it and is no longer
offered for new choices. Renaming changes the name everywhere it is shown,
including old revisions — it is for fixing a spelling, not for changing
meaning.

| List | Owner | Edited from | Default entries |
|---|---|---|---|
| Vessel types | core | **Settings** (new "Vessel types" section) | Bulk carrier, Oil tanker, Chemical tanker, Gas carrier (LPG/LNG), Container ship, General cargo, Ro-Ro, Passenger, Offshore / supply, Tug |
| Departments | documents | **Documents: ⋯ → Lists…** | Deck, Engine, HSEQ/SSQE, Crewing, Technical, Operational, Director (DPA, SSO), Commercial/Chartering, Purchasing |
| Change types | documents | **Documents: ⋯ → Lists…** | Content, Editorial, Formatting, Regulatory |

Why Documents' lists are edited inside Documents and not in Settings:
`CLAUDE.md` §7 — adding to a module must not require changes in the shell.
Vessel types are core because the vessel record is core.

Office only, everywhere. On a vessel installation the lists are read-only
(they will arrive by package in step 7).

Defaults are **seeded from code into an empty list only**, the same way
`DocumentStandardFolders::ensureSeeded()` works, so the office's edits are
never overwritten.

The vessel form (`VesselEditForm`) gains **Vessel type** (optional, from the
list). The developer fills it in once for each vessel.

## 5. Applies to — what it does in this step

Stored and shown (properties, register, overview); the register can filter
by "applies to vessel X", which means: All, or X's type is ticked, or X is
named. A vessel with no type set matches only "All" and "named" — the register
shows a hint listing vessels with no type.

It does **not** yet hide anything from anyone. Using it to decide what goes to
which vessel is step 7.

## 6. Rev 0

- New column on the document: **`first_revision_number`** — `0` for every
  document created from now on, `1` for documents that already exist (the
  migration's default), so existing history is never renumbered.
- The next number = highest existing + 1, or `first_revision_number` when
  there is none. In a Collection each page counts from the document's
  `first_revision_number` too; File documents likewise.
- Applies to `DocumentRevisionStore::nextSpaceNumber()` / `nextPageNumber()`,
  which today use `COALESCE(MAX(number), 0) + 1`.
- **Search the module for every place where a revision number of 0 is read
  as "no revision"** (`number > 0`, `== 0`, `int number = 0` used as a
  sentinel, "Rev 0" hidden as empty) and fix each one. A test (§9) proves a
  Rev 0 document shows "Rev 0" everywhere.

## 7. Data

All by **the next migration(s)** — Claude Code picks the numbers from
`migrations/`. Additive only (`ALTER TABLE … ADD COLUMN`, new tables); no
table rebuild should be needed. If one is, use the TABLE-REBUILD mode.
Standard audit/sync columns on every new table (`CLAUDE.md` §6.5).

**Core**
- `lookup_item` — `list_key` (`VESSEL_TYPE` / `DOCUMENT_DEPARTMENT` /
  `DOCUMENT_CHANGE_TYPE`), `name`, `position`, `retired_at` (NULL = in use).
  One generic table rather than three identical ones; core owns it, modules
  use it through a small core repository. `list_key` is free text so a later
  module can add its own list without a migration.
- `vessel.vessel_type_id` → `lookup_item`, nullable.

**Documents**
- `document_space`: `document_number`, `owner_department_id`,
  `applies_to` (`ALL` / `TYPES` / `VESSELS`, default `ALL`),
  `review_interval_months` (nullable), `first_revision_number`
  (default 1 — §6), `archived_at`, `archived_reason`.
- `document_applies_to` — `document_id`, `vessel_type_id` or `vessel_id`
  (exactly one set). Rows replaced in one transaction when properties are
  saved (soft delete the old rows).
- `document_space_revision` and `document_page_revision`: `change_type_id`
  and `effective_date` (`YYYY-MM-DD`), both nullable in the schema because old
  revisions have none (shown as "—"); **required by the service** for every
  new revision.
- `document_review` — `document_id`, `reviewed_on` (`YYYY-MM-DD`), `note`.

Update `CLAUDE.md` §5 (core owns `lookup_item`; the new documents tables) —
a description of tables, not a rule change.

## 8. Where things go

- Next-review date, status and "applies to vessel X" are **domain** functions
  with no widgets and no SQL, unit-tested with plain values.
- Change type and effective date are validated in the **service** publish
  paths (`DocumentPublisher`, `DocumentFilePublisher`), not only in dialogs.
- The register is a table model in `ui/` over one repository read; one query,
  not one per row.
- `VesselRepository.cpp` is at 430 lines already: the vessel-type column
  goes in without growing it further where avoidable (`CLAUDE.md` §9).

## 9. Tests

All on temporary databases and throwaway settings (`CLAUDE.md` §10.1).

- Migration: on a database with real 016-era data (documents of each kind,
  revisions, a vessel) every row survives; existing documents get
  `first_revision_number = 1` and keep their numbers; `foreign_key_check`
  clean.
- Rev 0: a new Manual, a new Collection page and a new File document each
  publish as **Rev 0**, then Rev 1; an existing document continues from its
  highest number. Rev 0 is shown as "Rev 0" in tree tooltip, overview,
  header, history, register and publish dialog — prove the display fails
  first.
- Publish refused without a change type, in the service; effective date
  stored; future date shown as "takes effect".
- Superseded: older revisions marked in History / Revisions / File history;
  opening one shows the bar; Save as… of an old File version adds
  `-SUPERSEDED`.
- Archive: hidden unless "Show archived"; read-only; Unarchive restores;
  revisions intact.
- Review: next-due computed from effective date, from a recorded review,
  none when no interval; amber/red thresholds; alert counts per vessel.
- Applies to: All / types / named vessels matching, including a vessel with
  no type.
- Lists: seeded once into empty lists only; retire hides from choices but
  keeps existing uses; office-only, refused in the repository on a vessel.
- Register: columns, sort, each filter, CSV export content.
- Search finds a document by its number.
- Existing suites keep passing; list any changed assertion with its reason.

## 10. Not in this step

Sign-in, approval, Under Review / Approved (step 5); printed register and
manuals (step 6); using "applies to" and the effective date for distribution
(step 7); links between pages and templates (moved after step 7 unless the
developer asks sooner).

## 11. Housekeeping in this round

- `docs/roadmap-and-pending.md`: mark 3b and 3c done; record the new build
  order below; note the **shared-code changes** — 3c's backup before a
  database update (`core/PreMigrationBackup`, `MigrationRunner`), and this
  step's `lookup_item`, `vessel.vessel_type_id` and Settings → Vessel types —
  so the Certificates chat sees them.
- `CLAUDE.md` §11 — the Documents build order becomes:
  4 document control register; 5 people & sign-in + approval workflow;
  6 printed output; 7 office → vessel distribution & acknowledgement;
  8 forms, checklists & records; 9 audit reports & dashboard. Links and
  templates after 7. Identity (who you are) comes in step 5; **roles and
  permissions stay last**, as before.

Follow `CLAUDE.md` §9. `PROJECT-STATUS.md` entry, clean Debug + Release
rebuild, redeploy `dist\` (app closed), commit (spec on its own first), push.
