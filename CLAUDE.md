# Ship Management System — Project Rules

Read this file fully before making any change.
Module behaviour is specified in `docs/certificate-control-spec.md`. This file
holds architecture and conventions; that file holds the rules of the domain.

## 1. What this project is

A modular desktop application for ship management, used by vessel crew at sea
and by shore-based office staff. It runs offline on the vessel and synchronises
with the office when a connection is available.

Modules are built **one at a time**. Each module must be fully usable on its own
before the next one begins. The current module is stated in section 11.

## 2. Stack — do not substitute without asking

| Concern      | Technology                                          |
|--------------|-----------------------------------------------------|
| Language     | C++17                                               |
| GUI          | Qt 6 Widgets (NOT QML, NOT Qt Quick)                |
| Build        | CMake (>= 3.21)                                     |
| Compiler     | MinGW/GCC on Windows, GCC on Linux, Clang on macOS  |
| Database     | SQLite via Qt SQL (QSQLITE driver), office and vessel alike |
| Tests        | Qt Test                                             |
| Reporting    | QTextDocument + QPrinter (print + PDF)              |
| Tabular I/O  | CSV first. `.xlsx` via QXlsx only if CSV proves insufficient |

Cross-platform (Windows, macOS, Linux) from a single codebase is a hard
requirement. Never use platform-specific APIs (Win32, `windows.h`, registry,
backslash path separators). Use Qt equivalents: `QDir`, `QStandardPaths`,
`QFile`, `QDateTime`.

Do not add a third-party dependency without asking first.

## 3. Two installation modes, ONE binary

The same executable runs as either an office installation or a vessel
installation. There are never two codebases and never two builds.

On first launch the user chooses the mode. It is stored in a single-row
`installation` table in the core schema:

```sql
CREATE TABLE installation (
    id                 TEXT PRIMARY KEY,
    installation_mode  TEXT NOT NULL,   -- 'OFFICE' | 'VESSEL'
    node_id            TEXT NOT NULL,   -- 'OFFICE' | 'VESSEL-<IMO>'
    vessel_id          TEXT,            -- UUID, NULL when OFFICE
    -- ...audit columns...
);
```

| Behaviour                | OFFICE            | VESSEL                  |
|--------------------------|-------------------|-------------------------|
| Vessels visible          | entire fleet      | its own vessel only     |
| Ship selector in toolbar | shown             | hidden                  |
| Dashboard counts         | whole fleet       | its own vessel only     |
| Sync package             | one per vessel    | one, for itself         |

**The vessel filter is applied in the Repository layer, on every query, in one
place.** It is never applied in the UI and never left to a screen to remember.
A screen that forgets would leak another vessel's data to a crew member.

Expose it as a single accessor (e.g. `InstallationContext::vesselScope()`) that
repositories consult. Add a unit test asserting that in VESSEL mode no
repository can return a row belonging to another vessel.

## 4. Architecture — dependencies point downward only

```
UI layer          Qt widgets, dialogs, table models   — knows screens
Service layer     business workflows                  — knows rules
Domain layer      plain C++ entities and logic        — knows nothing else
Repository layer  SQL, database access                — knows storage
Core / infra      Database, Migrations, Logger, AuditTrail, Config,
                  InstallationContext, Vessel registry
```

Rules, in order of importance:

1. **The domain layer contains no Qt widgets and no SQL.** Plain C++ structs,
   enums and free functions. `QDate` / `QDateTime` / `QString` are permitted;
   hand-rolling date arithmetic would be worse. No widgets, no database, no I/O.
2. **SQL appears only in the Repository layer.** A `SELECT` or `INSERT` in a
   widget or a service is a bug.
3. **The UI layer contains no business rules.** A widget may format and display
   a value; it may not decide what the value should be.
4. Nothing ever calls upward.

**Why:** business rules must be reusable by the UI, the report generator, the
alert engine and the sync engine, and unit-testable without a window or a
database.

## 5. Which layer owns which table

- **Core owns things that exist independently of any module:** `installation`,
  `vessel`, `audit_log`, `app_setting`, `schema_version`, and `lookup_item`
  — the short editable lists (vessel types, document owner departments,
  document change types) in one generic table whose `list_key` says which
  list a row belongs to. It is core's because the vessel type belongs on the
  vessel record, which is core's; a module asks for its own list by key and
  so never reaches into another module's tables. `list_key` is free text on
  purpose, so a later module adds a list of its own by writing rows rather
  than a migration. The **screen** for editing one of those lists is not
  core's: `LookupListEditor` lives in `src/widgets/` (section 8), because
  core has no screens.
- **The certificates module owns:** `certificate`, `endorsement`,
  `certificate_extension`, `certificate_attachment` (named with the
  `certificate_` prefix, unlike `endorsement`, on purpose: this is one
  module among several the project plans to build, and the prefix keeps
  the name unambiguous once other modules have tables of their own).
  There is deliberately no `certificate_type` table — see
  `docs/certificate-control-spec.md` §5 for why.
- **The documents module owns:** `document_folder`, `document_space` (which,
  from the library step on, holds *documents* — Manual, Collection or File —
  not "spaces"; the name was kept to avoid renaming tables), `document_page`,
  `document_page_revision`, `document_space_revision`, `document_image`,
  `document_attachment` and its versions and revision links,
  `document_file_version`, `document_revision_text` (the search index), and
  from the document control register step `document_applies_to` (which
  vessels or vessel types a document is issued to) and `document_review` (a
  review that found no change needed) — see
  `docs/document-management-spec.md`, `docs/document-library-spec.md` and
  `docs/document-control-register-spec.md`. (`document` and
  `document_version` from the first spec's version 1.0 were dropped by a
  later migration.) The control data on the document itself — its number,
  owner department, applies-to mode, review interval, first revision number
  and archive mark — are columns on `document_space`; the change type and
  effective date of a revision are columns on the two revision tables.

There is **no equipment registry in this project**. Equipment and planned
maintenance belong to a future PMS module and are not this module's concern.
A certificate for an item of equipment is entered as an ordinary certificate
against the vessel, with a free-text `applies_to` field describing the item.

A module must never `#include` a header from another module's `domain/`,
`data/` or `ui/` folder. Cross-module communication goes through core only.

## 6. Non-negotiable data rules

These exist because two databases (ship and office) both create records while
offline. They cannot be retrofitted later.

1. **Primary keys are UUIDs stored as TEXT.** Never
   `INTEGER PRIMARY KEY AUTOINCREMENT`. Generate with `QUuid::createUuid()`.
   Reason: integer IDs collide when two offline databases merge.
2. **All timestamps are UTC, stored as ISO-8601 TEXT.** Convert to local time
   only for display. Reason: a vessel changes time zone weekly.
3. **Calendar dates** (issue, expiry, endorsement, survey) are stored as
   `YYYY-MM-DD` TEXT and are timezone-free. A certificate expiry is a calendar
   date, not an instant.
4. **Soft delete only.** Set `is_deleted = 1`. Never `DELETE FROM`. Reason: a
   deletion must replicate to the other side, and audit trails must survive.

   **The one exception: `document_page_draft_snapshot`.** That table holds the
   last five copies of a page's *unpublished* draft, so that pasting over a
   section and clicking away can be undone
   (`docs/documents-polish-before-import-spec.md` §1). When a sixth is
   written the oldest is removed with a real `DELETE`, in
   `DocumentDraftSnapshotRepository::deleteOldestBeyondLimit()`, and nowhere
   else in this program is that permitted.

   The two reasons for the rule do not apply to it. These rows are **local
   working copies**: they are never synchronised to the other side and are
   never part of a package, so there is no deletion for the other side to
   learn about. And they are not a record of anything — the audit trail of
   what a document *said* is `document_page_revision`, which is immutable and
   soft-deleted like everything else. A rolling buffer of five that in fact
   grew forever would be a buffer that helps nobody, and a soft-deleted row
   that nothing ever purges is the same thing wearing a flag.

   Chosen by the developer over the alternative of soft-deleting the oldest
   and purging after 30 days, on 15 Dec 2026. An exception written down is
   better than a rule quietly bent.

5. **Every table carries these columns:**

```sql
id           TEXT PRIMARY KEY,      -- UUID
created_at   TEXT NOT NULL,         -- ISO-8601 UTC
created_by   TEXT NOT NULL,
updated_at   TEXT NOT NULL,         -- ISO-8601 UTC
updated_by   TEXT NOT NULL,
is_deleted   INTEGER NOT NULL DEFAULT 0,
origin_node  TEXT NOT NULL,         -- 'OFFICE' or 'VESSEL-<IMO>'
revision     INTEGER NOT NULL DEFAULT 1
```

6. **Schema changes only ever happen via a new migration file.** Never edit a
   committed migration. Reason: installed copies already ran it.
7. **Derived values are never stored.** Certificate status, days remaining and
   survey windows are computed from dates at the moment of display, using
   today's date. Reason: a stored status goes stale the moment the app is
   closed for a week, and a stale alert is worse than no alert.
8. **Money and quantities are never `float` or `double`.** Use integer minor
   units.
9. **File paths stored in the database are always relative** to the relevant
   vessel's configured attachment folder, never absolute. Reason: that folder
   is copied between ship and office, and between machines, so only the part
   below the root may be stored.

   The one exception is `vessel.attachment_root_path`, which *is* absolute,
   because its whole job is to say where that root is on this machine right
   now. It is chosen per installation and re-chosen elsewhere, never carried
   across. Each vessel points at its own folder — see
   `docs/certificate-attachment-addendum-spec.md` §2; before that addendum
   there was one folder per installation, the one the database file sits in.

## 7. Module pattern

Each module implements `IModule` and is registered at compile time in
`ModuleRegistry`. There is no dynamic plugin loading.

```cpp
class IModule {
public:
    virtual ~IModule() = default;
    virtual QString id() const = 0;                      // "certificates"
    virtual QString displayName() const = 0;
    virtual QIcon   icon() const = 0;
    virtual QWidget* createMainWidget(QWidget* parent) = 0;
    virtual QList<Migration> migrations() const = 0;
    virtual QList<AlertProvider*> alertProviders() = 0;  // feeds sidebar badge
};
```

Adding a module must require zero changes to existing modules.

## 8. Folder layout

```
src/
  main.cpp
  app/                    shell: MainWindow, ModuleRegistry, navigation, badges
  core/                   Database, MigrationRunner, Logger, AuditTrail,
                          Config, InstallationContext, Vessel.
                          No screens: core must be usable without a window
  widgets/                shared UI pieces used by the shell and modules;
                          no business rules, no SQL
  modules/
    certificates/
      domain/             entities + rules; no widgets, no SQL
      data/               repositories; SQL lives here
      service/            workflows
      ui/                 widgets, dialogs, table models
migrations/               NNN_description.sql, applied in numeric order
docs/                     specifications, including the module spec
tests/                    unit tests, mirroring src/
resources/                icons, seed data, report templates
```

## 9. Coding conventions

- Classes `PascalCase`; functions and variables `camelCase`; members `m_`;
  constants `kPascalCase`.
- One class per file; filename matches the class name.
- `#pragma once` for header guards.
- Prefer `const` and references; pass heavy objects as `const T&`.
- No raw `new`/`delete` outside Qt parent-child ownership; otherwise
  `std::unique_ptr` / `std::make_unique`.
- No `using namespace` in headers.
- `enum class`, never plain `enum`.
- Functions do one thing; split anything over ~40 lines.
- **No source file exceeds ~300 lines.** Split along layer boundaries.
  When one class outgrows this — typically a repository, which keeps all
  SQL for its table, or a busy screen — move a self-contained piece into a
  small helper class in the same layer (e.g. `VesselArchiveActions` out of
  `VesselListWidget`), rather than spreading one class across two files.
  A helper that holds SQL stays in the repository layer and is used only by
  its own repository. (Decided by the developer after `VesselRepository.cpp`
  reached 557 lines.)
- Vessel field naming follows the IMO Compendium data model: `imoNumber`,
  `callSign`, `grossTonnage`, `portOfRegistry`, `flagState`.

## 10. How to work with the user

The user is a **complete beginner in C++** with basic programming logic, and is
an experienced maritime professional. Defer to them on domain rules; explain
carefully on C++.

- Build **one step at a time**. Finish and verify a step before starting the
  next. Do not scaffold five files ahead.
- After writing code, **explain what it does in plain language**, including why
  each design choice was made.
- Prefer clear code over clever code. No template metaprogramming, no premature
  abstraction, no design pattern without a stated reason.
- When there is a trade-off, state both options and recommend one with
  reasoning — never silently pick.
- Suggest a git commit after each working step.
- Never change the rules in this file without asking first.

### 10.1 Never run destructive commands against the real app-data folder

Added after step 7, where a visual verification step deleted a real database
by mistake. Root cause: on this Windows machine, `%APPDATA%` (where a
PowerShell `Copy-Item`/`Remove-Item` resolves) and the folder the running
application actually reads (a virtualized `AppData\Local\Packages\...\
LocalCache\Roaming\...` path) are **two different files with the same-looking
name**. A "back up, then delete, then restore" sequence backed up the wrong
one, deleted the real one, and the restore silently succeeded against the
wrong file too — nothing about the sequence looked broken until the data was
already gone.

Rules going forward:
- **Never run a delete, overwrite, or "restore" command against the real
  `%APPDATA%\Ship Management\...` folder or anything that resolves to it**,
  for any reason, including a screenshot or a "quick visual check."
- Any manual run of the application for a visual check must point at a
  throwaway data directory instead — e.g. a temporary folder passed via
  whatever mechanism `core/Database` uses to resolve its path, or a copy of
  the real folder made read-only first. The automated test suite is the tool
  for verifying behaviour; a manual run is for looking at it, not for
  generating data worth keeping.
- If a command's target path was not read back and confirmed immediately
  before running it, treat that as not yet confirmed — do not assume a path
  is correct because it looks right or worked last time.

**`--data-dir <folder>` is the way to run the app for a check.** It moves the
database, the log folder and every remembered setting into that folder, and
puts `— THROWAWAY DATA: <path>` in the title bar. A malformed option is an
error and the app refuses to start, so a typo can never silently open live
data. `tests/app/tst_DataDirectoryOption.cpp` holds it to all of that.

```
build\ShipManagement.exe --data-dir C:\some\throwaway\folder
```

A manual run of the application is allowed only like this (approved by the
developer, `docs/documents-editor-fixes-spec.md` §5):
- **always with `--data-dir`** pointing at a fresh throwaway folder;
- the build launched is **Claude Code's own** (`build\` or `build-release\`),
  never `dist\`, which is the developer's;
- **never interact with the developer's own window** — not even to minimise
  it. If that window is in the way, ask the developer to move or close it;
- close the launched instance afterwards, and say in the report what was run
  and what was seen.

The automated test suite remains the proof; a manual run is for looking.

### 10.2 Builds and deployment

Added after the step 4 follow-ups, where a report claimed "clean Debug and
Release rebuilds from empty build directories" and the developer could not
check it. The clean builds had been run in throwaway `build-clean\` and
`build-release-clean\` folders which were then deleted, so `build-release\`
still held the previous day's files, three new test executables were missing
from it, and the exe in `dist\` matched neither surviving folder. The builds
had in fact happened, but work that cannot be verified is indistinguishable
from work that was not done.

Rules going forward:
- **Builds are made only in `build\` (Debug) and `build-release\`
  (Release).** Never configure or build in another folder.
- A clean build **empties those two folders first** and then uses them. It
  does not use a folder of its own.
- **Build folders are never deleted after use.** They are the evidence that
  the build happened, and `.gitignore` already keeps them out of commits.
- `dist\` is always deployed from `build-release\ShipManagement.exe`.
- Every report states **which folders were used**, the **full-suite result
  from each**, and the **SHA-256 of `build-release\ShipManagement.exe` and
  `dist\ShipManagement\ShipManagement.exe`**, which must match.

## 11. Current status

- **Certificate Control — complete** (tag `certificate-control-v1.0`;
  patched as `certificate-control-v1.0.1` — anniversary dates of certificates a
  few days short of whole years, `docs/anniversary-dates-fix-spec.md`).
  **Part A of the v1.1 update round is in**, `docs/certificate-updates-spec.md`
  §1–§5: a search box; a Status / Document / Sort-by filter row with
  "Showing x of y" and a "Clear filters" empty state; one `needsAttention()`
  shared by the list, the category tabs and the sidebar badge, with the new
  "Survey window closing" threshold (migration 020, default 30) that keeps an
  open survey window out of the attention line until its last 30 days; dates
  typed as `dd/MM/yyyy` through `core/HouseDate` and `widgets/HouseDateEdit`,
  which changes every module's date fields; and an "Attached" column.
  **Part B (§6–§8) is not started**: "no issue date", the short-term
  certificate's own document, and merging several files into one PDF.
  Spec `docs/certificate-control-spec.md`; history in `docs/PROJECT-STATUS.md`;
  what was deferred, and why, in `docs/roadmap-and-pending.md`. Build order
  as it was carried out:
  1. Toolchain verified (blank Qt window builds and runs)
  2. Core infra: database connection, migration runner, logger
  3. First-run wizard: installation mode + vessel identity
  4. Vessel CRUD — first complete vertical slice
  5. Certificate CRUD — no separate type catalogue; each certificate carries
     its own name and survey-rule fields directly (see
     `docs/certificate-control-spec.md` §5)
  6. Endorsement model and `computeCertificateState()` + unit tests
  7. Certificate list screen: status colours, filters, days-left column
  8. Settings & `app_setting` — editable alert thresholds
  9. Alerts: sidebar badge, daily toast, filtered drill-down
  10. Renewal workflow
  11. Short-term extensions
  12. Attachments with archive-on-replace
  13. CSV import/export, one-vessel PDF statement
  14. ~~Reports~~ — dropped by the developer; step 13's PDF is enough.
  15. Database backup & restore (Settings, automatic daily backup,
      restore at startup and from first-run setup).
  Plus, outside the numbered steps: list usability fixes, S-14 list-number
  prefixes, vessel archive/restore, "latest annual survey counts",
  housekeeping, category tabs.
- **Active module:** Document Management — a simple Confluence-style
  module, `docs/document-management-spec.md` (version 2.0; version 1.0's
  file library was built and then removed by the developer). Build order:
  1. Spaces, page tree, rich editor, draft → publish (Manual spaces publish
     a whole-manual revision; Collection spaces publish page by page)
  2. History + compare + restore
  3. Attachments + search
  3b. The library — Company and per-vessel libraries, nested folders,
      documents of three kinds (Manual / Collection / File), standard vessel
      folders, three-column screen (`docs/document-library-spec.md`)
  3c. Discoverability — a toolbar above the library tree, icons and a
      Manual's own words, a middle column that offers the next step,
      side panels that cannot get lost, and a checked copy of the
      database before any migration
      (`docs/documents-discoverability-spec.md`)
  4. The document control register — document number and owner department,
     change type and effective date on every revision, status, superseded
     marks, archive, review dates and alerts, the register with filters and
     CSV, which vessels a document applies to, Rev 0, three editable lists
     (`docs/document-control-register-spec.md`) — **done**
  4b. Follow-ups after the on-screen check — the shared `src/widgets/`
     library, a window that fits the screen, Settings in tabs, Save and
     Cancel in the header while editing, a new Manual that starts with a
     section to write in, and an attention line that names each module's
     count in its own words (`docs/step4-followups-spec.md`) — **done**
  5. Editor and library redesign — no edit mode and autosaved drafts, an
     icon toolbar with a contextual table bar, computed section numbers,
     Warning/Caution/Note boxes, pictures that resize and move, the "On
     this page" outline, the library filter and drag-and-drop, and Delete
     for unused list entries
     (`docs/documents-editor-redesign-spec.md`) — **done**
  6. Word import — a `.docx` split into sections by its headings
  7. Printed output — PDF and direct print; company logo, header and
     footer (manual name and number, revision, date of issue, page x of y);
     Record of Revisions; List of Effective Pages; change bars
  8. People & sign-in + approval workflow — who you are, Under Review and
     Approved. Identity arrives here; roles and permissions still stay last.
  9. Office → vessel distribution & acknowledgement — packages, the
     master's receipt, and the first use of "applies to" and the effective
     date to decide what goes where
  10. Forms, checklists & records
  11. Audit reports & dashboard
  Later: links between pages, templates, flowcharts in the editor. The
  developer asked for Word import and printing before sign-in
  (`docs/documents-editor-redesign-spec.md` §12), which is why 6 and 7
  now come where 5 and 6 used to. Steps 6–11 get their own specs when
  they come up.
- **Not yet started:** ship-to-shore sync, role-based access control
  (deliberately last), the remaining future modules (PMS, spares, purchasing,
  vessel life monitoring, budget, crew), the audit trail viewer.

Role-based access control is applied **on top of** working functionality at the
end. Do not design around roles now — but record `created_by` / `updated_by` on
every row so the audit trail is already in place when roles arrive. Note that
"crew see only their own ship" is already delivered by VESSEL installation mode
(section 3) and is not a role concern.
