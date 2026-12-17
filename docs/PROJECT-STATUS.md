# Project Status

**Update this file at the end of every completed step.** It is the handover
document for any new session â chat, Cowork or Claude Code. Sessions do not
remember each other; this file is the memory.

Read alongside `CLAUDE.md` (architecture rules) and
`docs/certificate-control-spec.md` (module behaviour).

---

## Who is working on this

The developer is an experienced maritime professional and a **complete beginner
in C++**. Explain C++ carefully and in plain language; defer to him on domain
rules (certificates, surveys, HSSC, fleet operations). He knows that subject far
better than you do.

Working style agreed:
- One step at a time. Finish and verify before starting the next.
- Explain every file after writing it, and say *why* each choice was made.
- State trade-offs and recommend one option; never silently pick.
- Commit after each working step.

## Roles of each tool

| Tool | Job |
|---|---|
| **Claude Code** (Code tab) | Writes the C++. Runs builds and tests. |
| **Cowork / chat** | Architect and mentor. Reviews, discusses, revises specs and this file. Does **not** write production code. |
| **Qt Creator** | Where the developer reads, runs (Ctrl+R) and debugs (F5) the code. |

---

## Environment

| Item | Value |
|---|---|
| Repository | `D:\dev\ship-management` (GitHub: Kosttttt/ship-management, private) |
| OS | Windows |
| Qt | 6.11.1, MinGW 64-bit kit |
| Compiler | MinGW GCC 13.1.0 |
| CMake / Ninja | 3.30.5 / bundled with Qt |
| App data folder | `%APPDATA%\Ship Management\Ship Management System\` |
| Database file | `ship-management.db` in that folder |
| Log file | `logs\ship-management.log` in that folder |

Building from a terminal requires Qt's tools on PATH first â see step 2 notes in
git history. Qt Creator does this automatically and is the normal way to build.

Known open item: F5 debugging in Qt Creator does not stop on breakpoints. Qt
Creator also shows a warning that GDB is inappropriate for the binary format â
that warning is a false alarm (the executable is MinGW-built; the earlier
`libstdc++-6.dll` error proves it). Ctrl+R works. Revisit when a real need
arises.

## Producing a Release build

Not a build-order step â tooling, done once the developer wanted an app
that opens by double-clicking rather than through Qt Creator every time.

```powershell
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="C:/Qt/6.11.1/mingw_64"
cmake --build build-release
```

The target CMake produces is `ShipManagement` (declared at `CMakeLists.txt`
line 149, top level â not under `src/app/`), built to
`build-release\ShipManagement.exe`.

`dist\ShipManagement\` is where the standalone, shareable copy lives â
**not** `build-release\` itself, which also holds all 24 test executables.
`dist\` is a plain copy, not a build output: rebuilding `build-release\`
does **not** update it automatically. Before every redeploy, copy the
freshly built exe over the one already in `dist\ShipManagement\`, *then*
run:

```powershell
windeployqt --release --compiler-runtime dist\ShipManagement\ShipManagement.exe
```

This was missed once already â a redeploy that skipped the copy would have
bundled fresh DLLs around a stale exe, with a perfectly clean build log
giving no hint anything was wrong.

The console window is gated by build config in `CMakeLists.txt`
(`WIN32_EXECUTABLE`/`MACOSX_BUNDLE` set to `$<CONFIG:Release>`): Debug
keeps it, with `qInfo()`/`qDebug()` visible live; a Release build hides it
entirely, so diagnosing a Release build means reading the rotating log file
under `%APPDATA%\Ship Management\Ship Management System\logs` instead â
that file captures everything regardless of which build produced it.

`build-release/` and `dist/` are both in `.gitignore`, alongside the
pre-existing `build/` â added specifically because this project's `git add
-A` commit habit would otherwise have staged the entire Release build and
~40 Qt DLLs into git history on the next commit.

The console-window gate and the `.gitignore` update (plus
`docs/manual-test-checklist.md`, which had been sitting uncommitted since
it was written) were committed as `281ec62` and pushed to `origin/main`
(`6cb55f9..281ec62`).

The developer's shell is Windows PowerShell, where `&&` does not chain
commands the way it does in bash/PowerShell 7+ (`The token '&&' is not a
valid statement separator in this version`). Any suggested commit command
needs two separate commands, or `;`, instead of
`git add -A && git commit -m "..."`:
```
git add -A
git commit -m "..."
```

A related PowerShell gotcha, hit for the first time in step 6: PowerShell
does not escape double quotes when handing a string to a native
executable, so a commit message containing a quoted phrase (e.g. `"not
before issue"`) gets split into separate arguments and `git commit -m`
fails with a `pathspec ... did not match any file(s)` error â nothing gets
committed, but it's a confusing error to hit. Writing the message to a
temporary file and using `git commit -F <file>` avoids the whole class of
quoting problem; delete the temp file afterward.

A third one, found the hard way in step 7 (see that step's writeup for the
full incident): `%APPDATA%\Ship Management\Ship Management System\` â the
path this file's own table above lists as "App data folder" â and the
folder the running application actually reads from are **not always the
same file** on this machine. The app resolves its data folder via
`QStandardPaths::AppDataLocation`, and something about how it's currently
launched routes that to a virtualized
`AppData\Local\Packages\...\LocalCache\Roaming\...` path instead of the
plain `%APPDATA%` path a PowerShell command sees. **Never run a delete or
overwrite command against either path** â see `CLAUDE.md` Â§10.1 for the
full rule. If the actual data folder in use ever needs confirming, log it
at startup rather than assuming which of the two it is.

---

## Completed steps

### Step 1 â Qt shell â
Minimal Qt 6 Widgets application with CMake. `MainWindow`, `main.cpp`, folder
structure from `CLAUDE.md` Â§8. Builds clean, window opens.

### Step 2 â Core infrastructure â
- `core/Logger` â replaces Qt's message handler, writes console + rotating file
  (5 MB Ã 5 backups), UTC timestamps, mutex-protected for future threading.
- `core/Database` â owns the single SQLite connection. Path resolved via
  `QStandardPaths::AppDataLocation` (no platform-specific code).
  `PRAGMA foreign_keys = ON`.
- `core/MigrationRunner` â applies numbered `.sql` files in order, records them
  in `schema_version`, one transaction per migration, SHA-256 checksum guard
  against edited migrations, statement splitter that respects comments and
  quoted strings.
- `migrations/001_create_installation.sql` â the `installation` table with a
  `singleton` constraint and a CHECK enforcing the OFFICE/VESSEL â `vessel_id`
  rule.
- Migrations are compiled into the binary via Qt resources (`:/migrations/â¦`).
  **Adding a new migration means adding a line to `CMakeLists.txt` â forgetting
  this means the migration silently never runs.**
- `core` builds as a static library `ShipCore`, linked by both app and tests.
- 13 unit tests (Qt Test), all passing.

Two defects found during verification and fixed:
1. `id TEXT PRIMARY KEY` permitted NULL â in SQLite only `INTEGER PRIMARY KEY`
   is implicitly NOT NULL. Now explicit. This affects **every future table**;
   always write `TEXT PRIMARY KEY NOT NULL`.
2. Startup errors were logged after the modal dialog, so force-closing the
   dialog left no trace. Now logged before.

### Step 3 â First-run wizard & vessel table â
Full design in `docs/first-run-wizard-spec.md`. Built and verified end to end,
including driving the real wizard through the GUI, not just unit tests.

- `migrations/002_create_vessel.sql` â the `vessel` table, brought forward
  from step 4 because the wizard needs a vessel row to point at.
- `core/ImoNumberValidator` â the check-digit rule, a pure function with no
  widgets and no SQL.
- `core/InstallationContext` / `core/InstallationRepository` â the read-only
  context and the one file in this step containing SQL. Both `create*`
  methods write in a single transaction.
- `app/FirstRunWizard`, `InstallationModePage`, `VesselIdentityPage` â the
  `QWizard`, one class per file.
- `core/SqlStatementSplitter` extracted out of `MigrationRunner.cpp`,
  resolving the technical-debt item recorded after step 2. `MigrationRunner.cpp`
  is now 272 lines, `SqlStatementSplitter.cpp` 51 â both comfortably under the
  ~300-line limit in `CLAUDE.md` Â§9.
- 53 unit tests (9 splitter, 13 migrations, 16 IMO validator, 15 installation
  repository), all passing, run against an in-memory database with the real
  migrations applied.

One defect found during GUI verification and fixed:

Pressing Enter reaches `QDialog::accept()` directly, bypassing whichever page
the Finish/Next button was showing. The first fix only checked whether the
current page was complete, which wasn't enough â the very first Enter on
page 1 called `accept()` instead of advancing to page 2, because the mode
page is always complete. `FirstRunWizard::accept()` now checks two things:
the current page must be complete, **and** it must actually be the last page
(`nextId() == -1`); otherwise it calls `next()` instead. Confirmed no errors
logged and the full keyboard path completes correctly afterward.

### Step 4 â Vessel CRUD â
Full design in `docs/vessel-crud-spec.md`. Built and verified end to end,
including screenshots of both screens and a real Save through the GUI (click
guarded by a foreground-window check after an earlier attempt using global
keystrokes leaked a keystroke into an unrelated window â no harm done, but
global `SendKeys`-style input is now avoided for this reason).

- `core/Vessel` / `core/VesselRepository` â the first consumer of
  `InstallationContext::vesselScope()`. The scope filter and the
  `is_deleted = 0` exclusion are both applied inside `list()`/`findById()`
  themselves, not left to the screen. `create()` refuses under a VESSEL
  context; `update()` refuses any id other than the installation's own
  vessel under VESSEL mode.
- `update()` is the project's first `UPDATE` statement: it sets
  `revision = revision + 1` in the SQL itself and never mentions
  `created_at`/`created_by`, so those columns cannot be touched by accident.
- Blank optional fields (`call_sign`, `gross_tonnage`, `port_of_registry`,
  `flag_state`) store as SQL `NULL`, not `''`/`0`, so "not entered" stays
  distinguishable â same convention `InstallationRepository` already used
  for `vessel_id`.
- `app/VesselEditForm` â one `QWidget` reused by both `VesselEditDialog`
  (OFFICE, Add and Edit) and `VesselDetailPage` (VESSEL, no dialog chrome,
  no list to return to). Gross tonnage uses a `QSpinBox` with minimum 0, so
  "never negative, never a fraction" is enforced by the widget itself.
- `app/ImoNumberMessages` extracted from the step-3 wizard so the wizard and
  this form report the same IMO problem with the same wording.
- `src/app/` became a static library, `ShipApp`, so the widget test can link
  the same code the application runs. `main.cpp` is the only file left
  outside it.
- 85 unit tests total, all passing, across 7 suites. `tst_VesselRepository`
  was split into `tst_VesselRepositoryScope` / `tst_VesselRepositoryWrites`
  with a shared `VesselTestSupport.h` fixture, once the combined file passed
  the ~300-line guideline.

One defect found during verification and fixed:

`create()`/`update()` checked IMO uniqueness by excluding the row's own id
with `id != ?`, binding a default-constructed (null) `QString` for a new
vessel. A null `QString` binds as SQL `NULL`, and `id != NULL` evaluates to
unknown rather than true in SQL â so the exclusion clause silently matched
nothing, and every duplicate IMO number fell through to the database's raw
`UNIQUE` constraint error instead of the friendly message spec Â§6 requires.
Fixed by adding the `AND id != ?` clause only when there is an id to
exclude. A test now asserts the string `"UNIQUE"` never reaches the user.

### Step 5 â Certificate CRUD â
Full design in `docs/certificate-crud-spec.md`. Built and independently
verified file-by-file against that spec (migration, domain, repository,
both UI files, `IModule`/`ModuleRegistry`, `MainWindow`) â not just from
Claude Code's own report.

- `migrations/003_create_certificate.sql` â the `certificate` table. Every
  certificate carries its own `name`, `category`, and survey-rule fields
  directly, per the architecture decision below. `expiry_date` is nullable;
  `previous_certificate_id` is deliberately absent (it belongs to step 9,
  the renewal workflow, since nothing can populate it before then). A CHECK
  constraint backstops the "no expiry means no survey requirement" rule.
- `modules/certificates/domain/Certificate` â a plain struct plus a
  `CertificateCodes` namespace for enum â database-string mapping.
  `CertificateCategory` has a fourth value, `Unset`, alongside the three
  real categories â never stored, used only so the form and repository can
  represent "no category chosen yet". See the decision below.
- `modules/certificates/data/CertificateRepository` â the module's only SQL
  file. Mirrors `VesselRepository`: the VESSEL-mode scope filter is applied
  inside `list()`/`findById()` themselves; `create()`/`update()` refuse
  outright, with a message, for another vessel's certificate under VESSEL
  mode; the no-expiry-with-survey rule is checked with a friendly message
  before the raw CHECK constraint; `update()` bumps `revision` and touches
  only `updated_at`/`updated_by`, exactly as `VesselRepository::update()`
  does.
- `app/IModule`, `app/ModuleRegistry` â the module interface from
  `CLAUDE.md` Â§7, and the fixed compile-time list of modules. Registering a
  module is one line in `ModuleRegistry`'s constructor. `AlertProvider` is
  only forward-declared â its interface is deferred to step 8, the first
  step with something to report through it.
- `modules/certificates/CertificatesModule` â the first `IModule`. Its
  `migrations()` returns an empty list on purpose: `migrations/` stays one
  flat, globally-numbered folder driven by `CMakeLists.txt`, not scattered
  per module.
- `modules/certificates/ui/CertificateEditForm` â the thirteen editable
  fields, grouped into `QGroupBox` sections inside a `QScrollArea`. The "no
  expiry" checkbox doesn't just grey out the survey checkboxes when ticked,
  it clears them â an invalid combination must not survive hidden behind a
  disabled control, ready to be saved if the box is unticked again later.
- `modules/certificates/ui/CertificateEditDialog` â wraps the form in
  Add/Edit, the same shape as step 4's `VesselEditDialog`. New method
  `setVesselId()` added to the form (see the defect below) alongside
  `setCertificate()`.
- `modules/certificates/ui/CertificateListWidget` â one table per vessel,
  shared by both installation modes (unlike vessels, a single vessel still
  carries dozens of certificates, so there was no reason to split this into
  two screen classes). Three states: an explicit "select a vessel above"
  prompt, a populated table, and an empty-but-scoped table â the prompt is
  a distinct label rather than an empty table, since an empty table would
  read as "this vessel has no certificates," a different fact.
- `app/MainWindow` gained the sidebar (`Vessels` fixed first, then one row
  per registered module) and, in OFFICE mode only, a toolbar vessel
  selector that starts unselected. `MainWindow` wires the selector directly
  to the certificates screen via a `qobject_cast` rather than a general
  "vessel-scoped module" abstraction â documented in the header as the one
  piece of direct wiring the spec sanctions, to be generalised the moment a
  second per-vessel module exists.
- 142 unit tests total, across 13 suites. `tst_CertificateRepositoryWrites`
  was split into `tst_CertificateRepositoryValidation` (what the repository
  refuses) and `tst_CertificateRepositoryWrites` (what it stores) once the
  combined file passed ~300 lines, the same pattern used for
  `tst_VesselRepository` in step 4.

Two defects found during verification and fixed:

1. `CertificateEditDialog`'s Add mode called `setCertificate()` with a
   default-constructed `Certificate`. A default-constructed certificate has
   a null `expiryDate`, which domain-correctly means "never expires" â but
   is the wrong default for a *new* certificate, where most certificates do
   expire. The dialog opened with "does not expire" already ticked. Fixed
   by adding `CertificateEditForm::setVesselId()`, which tells the form
   which vessel it belongs to without touching any field, so Add mode keeps
   the form's own constructor-set defaults (an expiry date five years out).
   Confirmed by reading the fixed code directly: Add mode now calls only
   `setVesselId()`, never `setCertificate()`.
2. The test helper matched checkboxes by fuzzy substring text (`"inter"`),
   which matched `"&Interim certificate"` before
   `"Requires an inter&mediate survey"` and ticked the wrong one. Fixed by
   looking widgets up by Qt object name instead of label text; a new test
   asserts the interim and intermediate-survey checkboxes are genuinely
   distinct controls.

A smaller, harmless deviation from spec noticed on review: `intermediate_mode`
is `NOT NULL DEFAULT 'ADDITIONAL'` rather than the nullable column the spec
suggested. A reasonable simplification â every certificate needs *some*
value there the moment a UI combo box is involved, since a combo always has
a selection â and it matches how the form and repository already treat it.
No action needed.

### Step 5 addendum â vessel selector fix, "No." field, Issue Date column â
Full design in `docs/certificate-crud-spec.md` Â§8, written after the developer
tried step 5 hands-on and found a real defect plus two things he wanted the
list to show. Built and independently verified file-by-file, including
reading the new migration, the domain rule, the repository backstop, the
form validator, the new sort-aware table item, the selector-refresh fix, and
the new/expanded tests â not just from Claude Code's own report.

- Â§8.1 fix: the OFFICE toolbar vessel selector didn't see a vessel added
  from the "Vessels" screen until restart, because it was populated once at
  `MainWindow` construction and nothing told it to re-read afterwards.
  `VesselListWidget` now emits `vesselsChanged()` after a successful add
  *and* after a successful edit (a rename changes both the label and where
  it sorts). `MainWindow::refreshVesselSelector()` re-reads the fleet and
  restores the current selection **by id**, not position, since inserting a
  vessel can shift where others sit alphabetically. The selector's initial
  population now goes through this same method, so there's one code path
  instead of two that could drift apart.
- Â§8.2: a new optional `list_number` field ("No.") â a short company
  reference like "15D", used in place of a certificate's full name.
  `migrations/004_add_certificate_list_number.sql` adds the column (a new
  migration, since `003_create_certificate.sql` is already committed and is
  never edited). The format â digits, then letters, nothing else â is
  enforced in one place, `CertificateListNumber` in the domain
  (`pattern()`/`isValid()`/`lessThan()`), and every layer uses that same
  rule: the form's `QLineEdit` validator is built from `pattern()` so an
  invalid keystroke never appears on screen; the repository's `validate()`
  calls `isValid()` as a backstop for anything that arrives another way (a
  future CSV import); the migration's `CHECK` constraint (written with
  `GLOB`, since SQLite has no regular expressions) is the final backstop.
  Sorting is why the format matters at all: as free text, "15D" would sort
  ahead of "3A", because `'1'` precedes `'3'` as a character. A new
  `QTableWidgetItem` subclass, `ListNumberItem`, forwards its `operator<`
  to `CertificateListNumber::lessThan()` so the list sorts by what the
  number means, not by its characters.
- Â§8.3: an `Issue Date` column, using data already stored since migration
  003 â no schema change, just a new column.
- Certificate list column order is now **No. Â· Name Â· Issue Date Â· Expiry
  Date Â· Category**, default-sorted by No. ascending, with blank numbers
  sorting after every certificate that has one (so the ones the fleet
  refers to by number stay together). Clicking any header still re-sorts
  by that column.
- 190 unit tests total, across 15 suites (was 142/13) â five new (a new
  `tst_VesselSelectorRefresh` suite covering the selector defect, a new
  `tst_CertificateListNumber` suite testing the domain rule directly, plus
  additions to `tst_CertificateRepositoryValidation` and
  `tst_CertificateListWidget`).

Verified on screen, not just in unit tests (database backed up first, then
restored): the list actually renders `3A`, `9`, `15D`, then a blank row in
that order â the exact case plain-text sorting would have gotten wrong; the
form's validator refused a hyphen and a digit typed after a letter, live,
as keystrokes; and migration 004 applied cleanly to a database that already
had 001â003 on it, confirming 003 was never touched and `ALTER TABLE ...
CHECK` works against a populated table.

Judgment calls made and reviewed:
- The migration's `CHECK` constraint (GLOB-based) and the domain's
  `isValid()` (regex-based) encode the same rule two different ways, since
  SQLite has no regex support â a place the two could in principle drift.
  Tests pin both sides independently, and both were checked against the
  same set of examples during review; no drift found.
- Letters compare case-insensitively (`3a` and `3A` are the same
  certificate to a person), with a case-sensitive tiebreak only so the sort
  is stable. The spec didn't say; the validator permits both cases, so a
  rule was needed.
- Blank-last only holds under the default ascending sort; clicking the
  header to sort descending puts blanks first, because Qt's table sort
  reverses `operator<`. This matches what Â§8.2 actually specifies (the
  *default* sort) rather than a stronger "always last" rule, which would
  need custom sort handling not asked for.
- The certificate row's id â used to know which row a double-click is
  editing â moved from the Name cell to the new No. cell, since it rides on
  column 0 and column 0 is now No. Invisible to the user either way.

One minor note, not a defect: `MainWindow.cpp`'s new
`refreshVesselSelector()` uses `QSignalBlocker` without an explicit
`#include <QSignalBlocker>` â it compiles today because another Qt header
pulls it in transitively, but that's not guaranteed across Qt versions or
compilers. Worth adding the explicit include next time this file is
touched; not worth a separate pass for on its own.

### Step 6 â Endorsement model & `computeCertificateState()` â
Full design in `docs/certificate-endorsement-spec.md`, written after a design
discussion covering five open questions â endorsement fields, where the
model lives, deferring extensions, hardcoding `AlertThresholds` until
Settings exists, and a correction to the late-endorsement matching rule
(below). Built and independently verified file-by-file against the spec â
migration, every domain file, the repository, both new UI classes,
`CertificateEditDialog`'s wiring, `CertificatesModule`, `CertificateListWidget`,
`CMakeLists.txt`, and all new/changed test files â not just from Claude
Code's own report. That verification caught a real, build-breaking gap; see
below.

- `migrations/005_create_endorsement.sql` â the `endorsement` table.
  `survey_type` is `NOT NULL` (not nullable) with a 4-code CHECK
  (`INITIAL`/`ANNUAL`/`INTERMEDIATE`/`RENEWAL`), the same audit columns as
  everywhere else, no foreign key to `certificate` â same trade-off as
  `certificate.vessel_id`, resolved the same way for consistency.
- `modules/certificates/domain/Endorsement` â a `SurveyType` enum with an
  `Unset` sentinel (mirrors `CertificateCategory::Unset`), the `Endorsement`
  struct, and a `SurveyTypeCodes` namespace mirroring `CertificateCodes`.
- `modules/certificates/domain/CertificateState` â the pure function at the
  heart of this step. `computeCertificateState(certificate, endorsements,
  thresholds, today)` takes `today` as a parameter rather than reading
  `QDate::currentDate()` itself, which is what makes every rule in
  `certificate-control-spec.md` Â§4 unit-testable without mocking the clock.
  Returns `ExpirySeverity`, `SurveySeverity`, a combined `DisplayStatus`,
  `isValid`, `daysLeft` (negative once overdue), the next outstanding
  survey and its window, and a human-readable `reason` string (including a
  note when a survey was completed late).
- `modules/certificates/domain/SurveySchedule` â split out of
  `CertificateState.cpp` once that file reached 349 lines and a genuine
  seam appeared: window/anniversary arithmetic is a distinct concern from
  severity/display logic. Both files now sit comfortably under the
  ~300-line guideline. Contains the anniversary and window calculations and
  the two-pointer greedy matching walk described below.
- `modules/certificates/data/EndorsementRepository` â mirrors
  `CertificateRepository`'s shape. Since `endorsement` has no `vessel_id` of
  its own, VESSEL-mode scope is applied *transitively*: a SQL `JOIN`
  against `certificate` in `list()`, and a `loadParentCertificate()` lookup
  in `create()` that does double duty â it enforces scope and supplies the
  certificate's `issue_date` for the "endorsement can't predate the
  certificate" check, in one query. Add-only this step, no `update()`/
  `delete()` â left open deliberately, since how a correction to a
  compliance record should work is a real design question nothing yet
  depends on.
- `modules/certificates/ui/EndorsementEditForm` / `EndorsementEditDialog` â
  the add screen. When a certificate requires only one kind of survey, the
  type shows as a fixed label with no combo box at all â one option is not
  a choice. When it requires both, the combo only ever offers Annual/
  Intermediate; `INITIAL`/`RENEWAL` are storable in the schema but never
  offered here.
- `modules/certificates/ui/CertificateEditDialog` gained an Endorsements
  section (a table + "Add Endorsement" button), shown only when editing an
  existing certificate that requires at least one survey type. That
  visibility decision is made once, from the certificate as saved, not
  live from the checkboxes as they're being edited â a requirement just
  ticked but not yet saved has no certificate id for an endorsement to
  point at.
- `CertificatesModule` and `CertificateListWidget` now thread an
  `EndorsementRepository` through to `CertificateEditDialog`, alongside the
  existing `CertificateRepository`.
- 245 unit tests total, across 19 suites (was 190/15) â four new suites:
  `tst_CertificateStateExpiry` and `tst_CertificateStateSurvey` (the
  pure-function tests, covering every edge case in
  `certificate-control-spec.md` Â§4.8 â leap-day anniversary clamping,
  30-day-month window clamping, short-term certificates with no
  anniversaries at all, expiry and survey both being wrong at once,
  REPLACES_ANNUAL vs ADDITIONAL intermediate modes, and the `daysLeft` sign
  flip), `tst_EndorsementRepository` (scope, validation, audit columns),
  and `tst_EndorsementUi` (section visibility, fixed-label-vs-combo
  behaviour).

**The late-endorsement matching rule** â a correction made to the spec,
not a defect in the build. `certificate-control-spec.md` Â§4.5's original
pseudocode required an endorsement to fall *within* its survey window to
satisfy it, which read literally meant a certificate that ever missed a
window would show Overdue forever, with no way back to valid even after
the missed survey actually happened. Caught and fixed in the spec before
this step was built: an endorsement now satisfies the earliest unsatisfied
anniversary whose window it falls on or after the opening of, with no
upper bound at the window's close â a late survey is still a survey, just
recorded as late in the `reason` string. Implemented in
`SurveySchedule::evaluateAnnual()`/`evaluateIntermediate()` as a
two-pointer greedy walk over date-sorted anniversaries and endorsements;
hand-traced against several examples during review, and covered directly
by `aSurveyCompletedAfterItsWindowClosedStillSatisfiesIt` /
`reasonRecordsThatASurveyWasLate` /
`eachAnniversaryClaimsTheEarliestEndorsementAvailableToIt` in
`tst_CertificateStateSurvey.cpp`.

Judgment calls made (Claude Code's, all reviewed and confirmed rather than
changed):
1. `daysLeft` goes negative once a date has passed, rather than clamping at
   zero â the natural signed meaning, pinned by a test.
2. Intermediate survey requires â¥3 anniversaries to exist at all (i.e. a
   â¥4-year certificate term) â a shorter term has nowhere to anchor the
   window, so it's reported as not required rather than inventing one.
3. An endorsement dated before the first window ever opens satisfies
   nothing â the correct reading of "on or after the opening," not a bug.
4. The Endorsements section's visibility is decided once at dialog
   construction, not live â see above.
5. A certificate with no expiry but with survey flags ticked still gets a
   sane answer from `computeCertificateState()` (`NotRequired`/`Valid`)
   even though the repository should already block that combination â
   cheap defense in depth, not dead code.
6. The `reason` string is assembled in the domain layer, not the UI, so
   alerts/tooltips/reports all describe a certificate's status identically
   without duplicating the logic.

**A verification episode worth recording**, since it nearly produced a
wrong entry in this file. Claude Code's first report of this step (245/19
tests passing, clean build) did **not** reflect the actual working tree at
`D:\dev\ship-management`: `CertificatesModule` and `CertificateListWidget`
were never updated to thread `EndorsementRepository` through to
`CertificateEditDialog`, so the code as it stood on disk would not
compile. This was caught only by reading the actual files via the device
bridge rather than trusting the summary â exactly the verification step
this project's process already calls for, and the reason it's worth
calling for. It took several rounds to pin down cleanly (a stale
device-bridge cache on the reviewing side briefly pointed suspicion the
wrong way too, before a plain visual check of the file, opened fresh from
the real project tree in Qt Creator, settled it) â but the fix itself,
once correctly identified, was small: four files, each needing
`EndorsementRepository` threaded through one more layer. Confirmed fixed
and re-verified line-by-line afterward, then confirmed again with a
genuinely clean rebuild (deleted build folder, reconfigured, built, ran
`ctest`) with the raw pass/fail output read directly rather than
summarized: 100% tests passed, 0 failed, 19 of 19.
**Takeaway for future steps: always ask for the raw build/test output, not
a description of it, and don't treat "I built and it passed" as verified
until the actual files backing that claim have been read.**

Committed as `1695141` and pushed to `origin/main`.

### Step 7 â Certificate list screen: status colours, filters, days-left â
Full design in `docs/certificate-list-status-spec.md`, written after a design
discussion that settled the column layout, the status colour/label table (the
developer's own scheme, overriding an earlier draft that grouped some
statuses together), the Survey From/To blank rules, and the severity-based
sort for the new Status column. Built and independently verified
file-by-file against the spec â `StatusItem`, the rewritten
`CertificateListWidget`, both CMake files, and the new test suite â not just
from Claude Code's own report.

- `modules/certificates/ui/StatusItem` â the seventh `QTableWidgetItem`
  subclass pattern in this project (after `ListNumberItem`): a label and
  background/foreground colour per `DisplayStatus`, sorted by severity via
  an override of `operator<` rather than alphabetically. The severity rank
  is simply `static_cast<int>(status)`, since `DisplayStatus` is already
  declared worst-last in the domain layer â commented in the code as
  load-bearing, since reordering that enum would silently reorder this
  column.
- `modules/certificates/ui/CertificateListWidget` â rebuilt around the new
  seven-column layout (`No. Â· Name Â· Status Â· Expiry Date Â· Survey From Â·
  Survey To Â· Days Left`; `Issue Date` and `Category` moved out, still on
  the edit dialog). `reload()` now calls `computeCertificateState()` once
  per certificate, reading `QDate::currentDate()` exactly once per reload
  and handing the same value to every row â the one legitimate place
  "today" is read in this whole call chain, since the domain function
  itself never reads the clock. A new "Show only certificates needing
  attention" checkbox filters in memory after computing state for every
  row (severity is a derived value, never stored, so there's nothing to
  filter on directly in SQL).
- Colour table exactly as specified by the developer: red for Expired,
  Survey Overdue, and Critical; orange for Expiring Soon; yellow for Survey
  Due; light green for Due Soon; Valid carries no background at all rather
  than a literal white fill, so an unremarkable certificate stays visually
  unremarkable and the screen doesn't need to change if the app ever gets
  a dark theme.
- 259 unit tests total, across 20 suites (was 245/19) â one new suite,
  `tst_CertificateListStatus`, covering all nine edge cases from spec Â§9
  plus three supporting tests (the filter keeping the right rows, Valid
  rows carrying no highlight, urgent rows carrying the exact specified
  colour values). The pre-existing column-layout test in
  `tst_CertificateListWidget.cpp` was updated in place for the new
  seven-column header row.

Judgment calls made (Claude Code's, all reasonable, no changes needed):
1. `Days Left` is stored via `Qt::DisplayRole` as an `int`, not as text, so
   the column sorts numerically (`-7` before `10`) rather than by string
   comparison. Displays identically either way; only the sort behaves
   correctly this way.
2. The test suite seeds every certificate's dates relative to
   `QDate::currentDate()` rather than fixed calendar dates, since the
   widget reads the clock itself (by design â the screen is the one place
   that's supposed to) and a test has no way to inject a fake "today" into
   it. This keeps every expected status stable no matter which day the
   suite actually runs.
3. Header-click sorting is tested via `table->sortByColumn()` directly â
   what a real click ultimately calls â rather than synthesising a mouse
   click at a computed header pixel offset.

**A data-loss incident during this step, unrelated to the code above.**
While taking a screenshot to visually confirm the colours, a PowerShell
backup-then-delete-then-restore sequence against the application's real
data folder deleted a populated database (two vessels the developer had
entered by hand, "test" and "test 2") and did not actually restore it â the
backup itself was silently taken from the wrong file. Root cause: on this
machine, `%APPDATA%\Ship Management\...` (where a PowerShell command
resolves) and the folder the running application actually reads (a
virtualized `AppData\Local\Packages\...\LocalCache\Roaming\...` path) are
two different files that look like the same path. No source file, test, or
committed work was involved â this was purely a side effect of a manual
verification step gone wrong. The two lost vessels were themselves test
data created earlier in this same project (during step 5's hands-on
verification), not real fleet data, so nothing of lasting value was lost â
but the near-miss was serious enough that a standing rule now exists in
`CLAUDE.md` Â§10.1: no command may delete or overwrite anything under the
real app-data folder, for any reason, and any manual visual check must run
against a throwaway data directory instead. Reported to the developer
immediately and directly, with the exact mechanism, rather than being
smoothed over or discovered later.

Committed as `33f90b0` and pushed to `origin/main`, alongside this
`PROJECT-STATUS.md` update, the `CLAUDE.md` Â§10.1 safety rule, and
`docs/certificate-list-status-spec.md`.

### Step 8 â Settings & `app_setting` â
Full design in `docs/settings-app-setting-spec.md`, written after a design
discussion that settled four questions: the singleton-table shape (copying
`installation`'s mechanism exactly, rather than a generic key/value table),
enforcing strictly-increasing thresholds with a friendly message ahead of
the raw CHECK constraint, adding the `last_alert_toast_date` column now but
leaving its behaviour to step 9, and an ungated Settings entry in the
sidebar. Built and independently verified file-by-file against the spec â
migration, both core files, the Settings screen, every wiring point
(`CertificateListWidget`, `CertificatesModule`, `MainWindow`, `main.cpp`),
both `CMakeLists.txt` files, and all five new/changed test files â not just
from Claude Code's own report. **No defects found.**

- `migrations/006_create_app_setting.sql` â the `app_setting` table. The
  singleton mechanism (`singleton INTEGER NOT NULL DEFAULT 1 UNIQUE CHECK
  (singleton = 1)`) is copied verbatim from `001_create_installation.sql`,
  confirmed byte-for-byte identical in intent. Two CHECK constraints: each
  threshold `> 0`, and the three strictly increasing â a correctness
  requirement, not tidiness, since `computeCertificateState()` tests them in
  that order and an out-of-order set would make a whole severity tier
  unreachable. Unlike `installation`, the single row is seeded by the
  migration itself, not a wizard â there's no decision for a user to make,
  since the defaults are already the right starting values. The seed
  `INSERT` builds a version-4-shaped UUID directly in SQL (`randomblob()`/
  `hex()`/`substr()`), since a migration can't call `QUuid::createUuid()`;
  `origin_node = 'LOCAL'`, matching the precedent `schema_version` already
  set, since this migration runs before the first-run wizard creates an
  `installation` row.
- `core/AppSetting` â a plain struct (`id`, three `int` thresholds default
  30/60/90, a nullable `lastAlertToastDate`), deliberately free of any
  dependency on the certificates module and of audit columns, matching the
  convention `Vessel`/`Certificate` already follow (the repository owns
  audit columns, not the struct).
- `core/AppSettingRepository` â `read()`/`update()`, no `create()` (the row
  always exists once migration 006 has run), no `InstallationContext` and no
  scope filtering (app settings are installation-wide, not vessel-specific).
  `validate()` checks positivity then strict ordering, both with named-pair
  messages (e.g. "Critical (%1 days) must be fewer than Expiring Soon (%2
  days)."), before the raw CHECK constraint is ever reached. `update()`
  deliberately never writes `last_alert_toast_date` â nothing owns that
  column until step 9, and a threshold save must not silently clear it.
- `app/SettingsPage` â a plain form, no dialog wrapper, editing the one
  settings row directly (the same shape `VesselDetailPage` uses for the one
  vessel in VESSEL mode). Three `QSpinBox` fields (range 1â3650 days) whose
  Save button is disabled live whenever the ordering rule is broken, with a
  hint label naming the offending pair â the same message the repository's
  own `validate()` would give, so the invalid combination is never actually
  something a user can submit. Loads via `read()`, saves via `update()`,
  reloads from the stored row afterward rather than trusting the form.
- Wiring: `main.cpp` constructs one `AppSettingRepository` alongside
  `VesselRepository`/`ModuleRegistry`, before the window, so it outlives
  every screen holding a reference to it â passed into `MainWindow`, which
  threads it into both `SettingsPage` and (via `CertificatesModule`)
  `CertificateListWidget`. `CertificateListWidget::reload()` is the one
  place an `AppSetting` (core) becomes an `AlertThresholds` (this module),
  translated a field at a time on the module's side of the architecture
  boundary â core knows nothing about `AlertThresholds`. A failed read
  leaves the hardcoded 30/60/90 defaults in place, the same "something
  reasonable beats nothing" call step 7 made for unreadable endorsements.
- "Settings" is a fixed sidebar entry, core rather than a module, placed
  **last** â after "Vessels" and every registered module â and visible in
  both installation modes with no role gating, since roles are layered on
  at the end of the project (`CLAUDE.md`'s development approach), not
  designed around now.
- 286 unit tests total, across 22 suites (was 259/20) â two new suites
  (`tst_AppSettingRepository` covering spec Â§8 items 1â6: seeded defaults,
  both ordering refusals with named-pair messages, zero/negative refusal,
  a valid update round-tripping and bumping revision, and the raw CHECK
  text never reaching the user; `tst_SettingsPage` covering item 7: the
  Save button's live validation, re-enabling once corrected, and a save
  actually writing through to the repository), plus two new cases added to
  `tst_CertificateListStatus` (items 8â9: an edited threshold changing what
  the list shows for the same certificate; a `read()` failure falling back
  to the hardcoded defaults rather than breaking the screen) and
  constructor-signature updates to `tst_ModuleRegistry` (a new
  `settingsEntryIsPresentInVesselModeToo` case, plus sidebar-count
  assertions updated for the third fixed entry) and
  `tst_VesselSelectorRefresh` (all `MainWindow` construction sites updated
  for the new `AppSettingRepository&` parameter).

Judgment calls made (Claude Code's, all reviewed individually):
1. The seed `INSERT`'s UUID, built from SQLite's own randomness rather than
   a fixed literal â confirmed correct: a literal would give every
   installation in the fleet the same settings-row id, which defeats the
   point of per-installation UUIDs.
2. `origin_node = 'LOCAL'` for the seeded row â confirmed correct, matching
   the precedent `schema_version` already set for the same reason (no
   `installation` row exists yet when this migration runs).
3. `AppSetting` carrying no audit fields, flagged as a literal-vs-convention
   interpretation call â confirmed correct: this matches the established
   `Vessel`/`Certificate` convention exactly (repository owns audit
   columns, domain struct doesn't), not a deviation from it.
4. `update()` never writing `last_alert_toast_date` â confirmed correct and
   load-bearing: without this, the first threshold save after step 9 ships
   would silently reset "have I shown today's toast" back to never-shown.
5. Settings placed last in the sidebar â confirmed correct per spec Â§6: a
   utility screen rather than somewhere work happens, so it belongs after
   the modules, not before or among them.
6. The certificate list not live-refreshing its already-rendered rows when
   Settings is saved on another screen, flagged as a possible follow-up â
   **accepted as shipped, not a defect.** The data itself is never wrong,
   only the on-screen severity colouring until the next `reload()` trigger
   (switching vessels, toggling the filter, or closing the add/edit
   dialog); the Settings screen's own confirmation text already sets that
   expectation ("Saved. The certificate list uses these the next time it
   loads."). Revisit only if step 9's alert engine ends up needing a
   cross-screen "settings changed" signal for its own reasons â the
   certificate list could piggyback on that rather than this screen
   inventing its own `vesselsChanged()`-style signal just for itself.

One minor, non-blocking nit found during verification, not a defect: two
comments â `CertificatesModule::alertProviders()` and a comment in
`tst_ModuleRegistry.cpp` â still say "the badge arrives in step 8," left
over from before step 6's build-order renumbering moved Alerts to step 9.
Purely cosmetic; worth a one-line fix next time either file is touched, not
worth a separate pass.

Committed as `a73a8dd` and pushed to `origin/main` (`ea88f23..a73a8dd`),
alongside this `PROJECT-STATUS.md` update and `docs/settings-app-setting-spec.md`.

### Step 9 â Alerts â
Full design in `docs/alerts-spec.md`, written after a design discussion that
settled the badge phrasing (text in the sidebar label, not a painted icon
overlay), the banner medium (in-app, not a native OS toast â cross-platform
consistency over polish), the severity rule (identical to the certificate
list's own "needs attention" filter, so the two can never disagree), and â
after an early version of the plan turned out to have a real gap â a
per-vessel banner design: one row per vessel with something outstanding,
each with its own View button, rather than one ambiguous fleet-wide count
with nowhere obvious to land when clicked. Built and independently verified
file-by-file against the spec â both new interface/class pairs, every
wiring point (`MainWindow`, `CertificatesModule`, `CertificateListWidget`,
`AppSettingRepository`), both `CMakeLists.txt` files, and the full new test
suite â not just from Claude Code's own report. **No defects found.**

- `app/AlertProvider.h` â the interface forward-declared since step 5,
  implemented for the first time. `VesselAttentionCount{vesselId,
  vesselName, count}` plus one method, `attentionByVessel()`, returning
  only vessels with something outstanding. Generic by design: nothing
  about it names certificates, so a second module could implement it later
  without a redesign â untested today, since only one module exists.
- `modules/certificates/CertificateAlertProvider` â the certificates
  module's implementation. Walks every vessel `VesselRepository::list()`
  returns (already scope-correct: the whole fleet in OFFICE mode, this
  installation's one vessel in VESSEL mode â nothing extra needed to keep
  a vessel installation from ever seeing another ship's data), and for
  each one counts certificates whose `DisplayStatus != Valid` â the exact
  rule the certificate list's own filter already uses. Same fallback
  contracts as `CertificateListWidget::reload()` throughout: a failed
  threshold read leaves the hardcoded 30/60/90 defaults in place; an
  unreadable endorsement list is treated as "none," not a hard failure.
  Same N+1-per-vessel shape step 7 already accepted for one vessel, now
  run across the whole fleet â not batched, deliberately, at this app's
  target scale.
- `core/AppSettingRepository::recordAlertToastShown()` â a new, narrow
  method that writes only `last_alert_toast_date`, kept deliberately
  separate from `update()` (which still never touches that column, per
  step 8) so a threshold save can never disturb the toast date and a toast
  can never disturb the thresholds.
- `app/AlertBanner` â the dismissible per-vessel panel. One row per
  `(vessel, module)` pair with something outstanding: vessel name, a
  sentence built from the count and the owning module's `displayName()`,
  and a View button. A single dismiss control closes the whole banner. The
  row sentence reads "certificates needing attention: 2" rather than the
  spec's suggested "2 certificates need attention" â Claude Code's own
  call, confirmed correct: the suggested phrasing breaks at a count of 1
  ("1 certificates need attention") with no generic way to singularise an
  arbitrary module's display name, so sidestepping subject-verb agreement
  entirely was the right fix, not a deviation worth reverting.
- `app/MainWindow` wiring: a `QHash<IModule*, int>` remembers which
  sidebar row belongs to which module, populated in the same loop that
  already builds one row per registered module. At startup, after the
  sidebar and every module screen exist: `showDailyAlertBanner()` combines
  every module's `AlertProvider` output, shows the banner and records
  today's date only if something is outstanding **and** it has not
  already been shown today (checked via `AppSettingRepository::read()`,
  with a failed read treated as "never shown," the same fallback contract
  as everywhere else this repository is read); `refreshAlertBadges()`
  rewrites each module's sidebar row with its live count regardless of
  whether the banner showed. A View click (`showAttentionFor()`) sets the
  target screen's "needs attention" filter before switching the vessel
  selector to the row's vessel, so only the filter's own reload and the
  vessel switch's reload happen â no third, redundant one â then switches
  the sidebar to that row. Written generically by `IModule*`, not by
  name, so a second per-vessel module would not require changing this
  method, only adding a sibling to the one `qobject_cast` inside it â the
  same "one piece of direct wiring, generalise once a second module
  exists" precedent `MainWindow` already documents for the vessel
  selector's own link to the certificates screen.
- `CertificateListWidget` gained `setNeedsAttentionFilter(bool)` (the
  banner's drill-down target; a no-op if the filter is already in the
  requested state, since `QCheckBox::setChecked()` only emits `toggled`
  on an actual change) and a new `certificatesChanged()` signal, emitted
  at the end of a successful `reload()`, that `MainWindow` uses to keep
  the sidebar badge live within a session without needing a restart.
- `CertificatesModule` gained a `VesselRepository` and a
  `CertificateAlertProvider` member (declared last, since it holds
  references to the four repositories before it); `alertProviders()`
  (previously `{}`) now returns the one non-owning pointer.
- 23 unit tests suites (was 22) â one new suite, `tst_Alerts.cpp`, covering
  all nine edge cases from spec Â§9 (nothing outstanding â no banner, no
  badge; one vessel outstanding plus the full drill-down; multiple vessels
  each getting their own row, and acting on one leaving the others alone;
  VESSEL mode seeing only its own vessel, including a second vessel's row
  deliberately left in the database to prove the provider ignores it;
  the once-a-day gate, and the badge staying live independently of it;
  the toast date being left untouched when nothing was actually shown;
  the toast date being recorded the moment the banner is shown, verified
  by constructing a second `MainWindow` in the same session and confirming
  it stays silent; a failed threshold read still producing counts; and the
  badge following `certificatesChanged()` without a restart) â plus the
  now-updated `tst_ModuleRegistry` assertion for `alertProviders()`.

**A process note, self-caught and disclosed, not a defect.** Claude Code's
first "clean rebuild" attempt silently was not clean: an earlier `cd` into
`build` for `ctest` had left the shell's working directory inside the
folder `Remove-Item` was trying to delete, which failed with "being used
by another process" â but because the output was piped, that failure
wasn't obviously visible, and the build that followed looked fine. Caught
by checking "deleted; present: True" rather than trusting the delete had
worked, before pasting anything here. Redone correctly (moved the shell
out first, killed lingering `tst_*.exe` processes, confirmed the folder was
genuinely gone) and the real clean output â 100% tests passed, 0 failed,
23 of 23 â is what's recorded above. Worth noting since this is exactly
the failure shape step 6's own verification episode warned about, caught
this time by the person building it rather than by review after the fact.

Two stale comments flagged as technical debt after step 8 (`CertificatesModule::alertProviders()`
and `tst_ModuleRegistry.cpp` both still saying "the badge arrives in step 8")
are gone as of this step, resolved naturally since both were rewritten for
real. No separate fix needed â removed from the technical-debt list below.

Committed as `09da662` and pushed to `origin/main` (`9735646..09da662`),
alongside this `PROJECT-STATUS.md` update and `docs/alerts-spec.md`.

### Step 10 â Certificate renewal â
Full design in `docs/certificate-renewal-spec.md`, written after a design
discussion that corrected the plan this file's own "Next step" section had
sketched. The original assumption â a new certificate row, linked back to
the old one via `certificate.previous_certificate_id` â was wrong: renewal
edits the **same** row in place, no new row is ever created, and that
column stays permanently unused. The discussion also exposed a factual
error of the reviewer's own, not a bug in the code: a claim that survey
windows were calculated from `issue_date` rather than `expiry_date` was
challenged by the developer and found wrong on re-reading
`SurveySchedule.cpp` â the code was already correct and needed no change.
File/document attachment ("new file, old one archived") was confirmed out
of scope, since no file storage exists anywhere in the app yet; deferred to
the future Document Management module. Built and independently verified
file-by-file against the spec â both `EndorsementRepository` files, both
`CertificateEditDialog` files, both `CertificateListWidget` files, the new
test suite, and `tests/CMakeLists.txt` â not just from Claude Code's own
report. **No defects found.**

- `modules/certificates/data/EndorsementRepository::deleteAllForCertificate()`
  â a new soft-delete method, scoped to one certificate's endorsements by
  `certificate_id`. Affecting zero rows is treated as success, not failure
  â a certificate with nothing recorded yet is a normal case, not an error.
- `modules/certificates/ui/CertificateEditDialog` gained a trailing
  `bool isRenewal = false` constructor parameter, guarded as
  `m_isRenewal(isRenewal && existing.has_value())` so renewal mode can never
  be true without an existing certificate to renew. In renewal mode: the
  title becomes "Renew â <name>", the OK button reads "Renew", and the
  Endorsements section is never shown â a stamp added there would belong to
  neither the old cycle (about to be cleared) nor the new one (no
  anniversaries exist until the new dates are saved). A successful save
  also calls `deleteAllForCertificate()`; if that call itself fails, the
  dialog still accepts rather than trapping the user with data already
  written, surfacing a separate warning instead â a sensible call beyond
  what the spec explicitly asked for, confirmed correct on review.
- `modules/certificates/ui/CertificateListWidget` gained a **Renew** button,
  separate from the existing double-click-to-edit action, enabled only when
  a row is selected **and** that certificate actually expires (a
  `kNeverExpiresRole` data flag on the row avoids a second database round
  trip to check). Clicking it loads the certificate's endorsement count,
  asks a confirmation naming what will be lost ("Renew '<name>'?" with
  nothing to lose; "Renewing '<name>' will clear its N recorded survey(s).
  Continue?" otherwise), then opens `CertificateEditDialog` in renewal mode.
  `addCertificate()`/`editCertificate()` both now pass `/*isRenewal=*/false`
  explicitly â see the defect avoided, below.
- Deliberately **not** one database transaction: the certificate update and
  the endorsement-clear are both simple unconditional single-table UPDATEs
  against a local SQLite file, and the bounded consequence of an unlikely
  half-failure (stale endorsements left behind, which the next state
  computation would simply treat as predating the new cycle and ignore)
  didn't justify the extra complexity.
- 24 unit test suites total (was 23) â one new suite, `tst_CertificateRenewal`,
  with 11 test cases: all nine edge cases from spec Â§7 (successful renewal;
  cancelling the confirmation; cancelling the edit dialog itself;
  Renew disabled with no selection; Renew disabled for a certificate that
  never expires; the confirmation wording with zero vs. some endorsements;
  the Endorsements section never appearing in renewal mode; an end-to-end
  check that a renewed certificate reads Valid afterward; double-click still
  opening the ordinary, non-destructive edit) plus two supporting tests for
  `deleteAllForCertificate()` itself (scoped to the right certificate only;
  zero rows affected is still success).

**A constructor-parameter footgun, caught and fixed by Claude Code before
it shipped, not a defect found on review.** Inserting `isRenewal` before
the existing trailing `QWidget* parent` meant the two pre-existing call
sites (`addCertificate()`, `editCertificate()`), which passed `this`
positionally as the dialog's fifth argument, would have silently compiled
with `this` implicitly converted to `bool true` â meaning every ordinary
Add or Edit would have secretly wiped the certificate's endorsements.
Caught during Claude Code's own review and fixed at both call sites before
reporting the step complete; confirmed correctly applied on independent
re-read.

**Three test-writing bugs, also self-caught and fixed during Claude Code's
own debugging cycle, not defects in production code:** a missing include; a
wrong test expectation that a certificate 20 days from expiry with one
endorsement would read Critical rather than the correct Survey Overdue
(unsatisfied later anniversaries outrank a merely-critical expiry, per the
existing step-6 rule); and `QMessageBox::done()` leaving `clickedButton()`
null, which made a simulated "Yes" read back as no button at all â fixed by
clicking the real button (`box->button(...)->click()`) instead. The final
test file, read in full during verification, reflects all three fixes
correctly, including a polling timer (rather than a zero-shot) to catch the
edit dialog once it exists.

Judgment calls made (Claude Code's, all reviewed and confirmed rather than
changed):
1. `selectedRow()` uses `m_table->selectionModel()->selectedRows()` rather
   than the spec's literal sample code (`QTableWidget::currentRow()`) â
   confirmed correct and a genuine improvement: `currentRow()` is Qt's focus
   cell, which can be set with nothing visibly selected, while the spec's
   own prose asked for "enabled only when the table has a selection." The
   deviation matches the spec's intent even though it doesn't match the
   exact code sample.
2. A failed `deleteAllForCertificate()` during renewal still lets the dialog
   accept â see above.

**New outstanding technical debt found during verification, not introduced
by this step but not previously flagged:** `CertificateListWidget.cpp` is
now 434 lines, well past the ~300-line guideline in `CLAUDE.md` Â§9. It grew
past that line sometime across steps 7â9 without being caught â step 7's
own note said it "grew but stayed under 300." Not split now: the file reads
as clearly separated methods (`reload()`, `fillRow()`, the renewal trio,
`addCertificate()`/`editCertificate()`), with no single obvious seam to
extract the way the statement splitter was pulled out of `MigrationRunner`
in step 3. Worth watching closely, since step 11 (Extensions) is likely to
touch this same file next.

Committed as `8ba1347` and pushed to `origin/main`, alongside this
`PROJECT-STATUS.md` update and `docs/certificate-renewal-spec.md`.

### Step 11 â Certificate short-term extensions â
Full design in `docs/certificate-extension-spec.md`, written after the
developer's own framing of the real-world event this step needed to
represent: sometimes class or flag issues a genuine short-term
certificate â a separate document â while a problem with the real
certificate's cycle is sorted out, and the original certificate is never
touched; once the problem is resolved, it simply continues being the
valid certificate it always was. That's a meaningfully different shape
from step 10's renewal, which edits the certificate's own row in place â
an extension changes nothing about the certificate itself. Built and
independently verified file-by-file against the spec â the migration, the
domain struct, both repository files, both dialog files, `CertificateState`,
both `CertificateListWidget` files, both `CertificateAlertProvider` files,
`CertificatesModule`, both `CMakeLists.txt` files, and the new test suite â
not just from Claude Code's own report. For the ~33 mechanical call-site
updates across four other test files, verification relied on the
compiler rather than re-deriving each one by hand: a missing
`CertificateExtensionRepository&` reference is a hard compile error, not
a silent behaviour change (unlike step 10's `bool isRenewal` footgun), and
the clean rebuild came back 193/193 build steps with zero errors. One
file's nine call sites were also spot-checked directly and all threaded
the new repository correctly. **No defects found.**

- `migrations/007_create_certificate_extension.sql` â the
  `certificate_extension` table. `expiry_date` is `NOT NULL`, unlike the
  certificate's own â a short-term certificate with no expiry isn't a
  meaningful concept, so there's no "does not expire" case to support
  here. No foreign key to `certificate`, the same trade-off as
  `endorsement.certificate_id`, resolved the same way for consistency. An
  index on `(certificate_id, is_deleted)` supports the one query shape
  this table is ever read by: "the active extension of one certificate."
- `modules/certificates/domain/CertificateExtension` â a plain struct,
  the same shape as `Endorsement`: `id`, `certificateId`, `expiryDate`,
  an optional `note`.
- `modules/certificates/data/CertificateExtensionRepository` â mirrors
  `EndorsementRepository`'s shape, including scope applied transitively
  through the parent certificate. `findActiveFor()` orders
  `created_at DESC LIMIT 1` even though `start()` already guarantees at
  most one active row â a defensive measure against a future sync merge,
  not a bug it's currently fixing. `start()` refuses a second active
  extension or a missing expiry date with a friendly message before any
  raw constraint. `resolve()` soft-deletes the active extension for a
  certificate (affecting zero rows is success, not failure) and â a
  detail the spec's prose under-specified but its edge-case list required
  â checks scope first, so resolving another vessel's certificate is
  refused with a message rather than silently affecting zero rows and
  reporting success.
- `modules/certificates/domain/CertificateState` gained a new optional
  parameter, `const std::optional<QDate>& activeExtensionExpiry`,
  defaulted to `std::nullopt` so every pre-existing call site is
  unaffected â confirmed by a dedicated test asserting omitting it is
  byte-identical to passing `std::nullopt` explicitly. When present, it
  takes over expiry-severity calculation through the exact same threshold
  logic already used for a certificate's own expiry, and survey
  evaluation is genuinely suppressed via the same "nothing to evaluate"
  path a certificate with no survey requirement already takes â no new
  `SurveySeverity` or `DisplayStatus` value was needed on either axis.
  The branch is checked **before** the `neverExpires()` guard, so an
  extension governs even in the (UI-prevented, but not repository-
  prevented) case of one somehow existing against a never-expiring
  certificate â confirmed correct: the alternative would silently discard
  a real document from an outside authority. `CertificateState` gained
  one new field, `activeExtensionExpiry`, a plain passthrough so the UI
  can ask this one question without a second lookup.
- `modules/certificates/ui/CertificateExtensionDialog` â a small dialog,
  its two fields (expiry date, optional note) built in directly rather
  than in a separate `*EditForm` widget, since nothing else needs to embed
  them. Defaults the expiry to three months out, with no date-range
  constraint â a plausible bridge-period starting point the user will
  usually overwrite with the date on the actual document.
- `modules/certificates/ui/CertificateListWidget` gained one button that
  does both directions of the action: "Start Short-Term Extensionâ¦" when
  nothing is active, "Short-Term Active â Resolve" when something is â
  resolving takes no confirmation dialog, since nothing is destroyed that
  couldn't simply be started again, and the row survives as history
  either way. Disabled with no selection or for a certificate that never
  expires, the same rule Renew already applies. **Renew is now also
  disabled while an extension is active** â renewing starts a fresh
  cycle, which doesn't fit while the real problem the extension bridges
  is still open; re-enabled the moment the extension is resolved. The
  Expiry Date cell shows the extension's date with a "â Short Term"
  suffix while one is active, with no new column, so every existing
  sort/filter behaviour stays untouched. Days Left now fills in for an
  extended certificate even when the certificate itself never expires,
  since the extension supplies a date to count to that the certificate
  alone does not.
- `modules/certificates/CertificateAlertProvider` â the second of exactly
  two places (`CertificateListWidget::reload()` is the other) that must
  look up a certificate's active extension and pass its date into
  `computeCertificateState()`, or the sidebar badge and daily banner
  would keep alerting on a paused survey schedule and disagree with what
  the list itself shows. Verified not just by reading the code but by
  Claude Code's own self-check: they temporarily reverted this one call
  site to prove the new test actually fails on exactly that gap, then
  restored it â the same discipline step 10's constructor-footgun catch
  showed, applied proactively this time rather than caught after the
  fact.
- `CertificatesModule` gained a `CertificateExtensionRepository` member,
  threaded into both `CertificateListWidget` and `CertificateAlertProvider`.
- 25 unit test suites total (was 24) â one new suite,
  `tst_CertificateExtension`, with 9 test functions covering spec Â§8's
  nine edge cases (starting an extension and seeing it on the list;
  refusing a second active one; the button disabled for a never-expiring
  certificate; resolving reverting the list to the certificate's own
  expiry; survey evaluation genuinely suppressed, not just hidden, proven
  against a certificate that would otherwise read Survey Overdue; Renew
  disabled while active and re-enabled once resolved; a resolved
  extension surviving as a soft-deleted row rather than vanishing;
  VESSEL-mode scope refusing another vessel's certificate for both start
  and resolve; and the alert provider genuinely excluding a
  paused-survey certificate, the self-checked case above) plus 4
  supporting functions (reading with nothing active or an empty id;
  refusing a missing expiry date or a nonexistent certificate; resolving
  with nothing active succeeding; and the "omitting the parameter changes
  nothing" guarantee). Call-site updates (not new test cases) ran to
  roughly 33 constructions across `tst_CertificateListStatus.cpp`,
  `tst_CertificateListWidget.cpp`, `tst_CertificateRenewal.cpp`, and one
  provider construction in `tst_Alerts.cpp`.

Judgment calls made (Claude Code's, all reviewed and confirmed rather
than changed):
1. The extension branch governing before the `neverExpires()` guard â
   confirmed correct, see above.
2. `resolve()` checking scope, which the spec's Â§5 prose didn't
   explicitly require but Â§8's edge-case list did â confirmed correct;
   the two sections of the spec genuinely pulled in different directions
   here, and resolving in favour of the edge case was the right call.
3. `findActiveFor()`'s defensive `ORDER BY created_at DESC` â confirmed
   reasonable, costs nothing today and protects against a future sync
   scenario the single-user case can't otherwise trigger.
4. No separate `*EditForm` widget for the extension dialog â confirmed
   correct; the spec only asked for the dialog files, and two fields
   don't justify a second class.
5. The three-month default with no date-range constraint â confirmed
   fine as a starting point, same convention as every other form's
   defaults in this app.

Committed as `73aed92` and pushed to `origin/main` (`7572a11..73aed92`),
alongside this `PROJECT-STATUS.md` update, `docs/certificate-extension-spec.md`,
and the rest of the 22-file change.

### `CertificateListActions` refactor â
Not a build-order step â a pure, no-behaviour-change split, planned at
the end of step 11 once `CertificateListWidget.cpp` crossed 566 lines.
`src/modules/certificates/ui/CertificateListActions.h/.cpp` now own the
two selection-driven buttons (Renew and the short-term extension
Start/Resolve) and everything that decides their enablement and labels;
`CertificateListWidget` keeps the table, `reload()`, and `fillRow()`.
A new `CertificateListRow.h` holds the three `Qt::UserRole` data-role
constants that used to be private to the widget's `.cpp` â they had to
become shared once one class writes them (`fillRow()`) and another reads
them back (every button-state check), with a `static_assert` in the
widget's `.cpp` tying the shared `kDataColumn` constant to the real
`Column::ListNumber` enum value, since the two are now declared in
different files.

Verified independently: `CertificateListRow.h`, both widget files, both
actions files, and the `CMakeLists.txt` registration all read exactly as
reported, object names are untouched (`renewCertificateButton`,
`certificateExtensionButton`, `certificateTable`, etc. â this is what
lets `MainWindow` and every existing test keep finding them by name),
and `git diff --stat -- tests/` being empty was independently confirmed
rather than taken on trust. **No defects found.** One small correction to
the write-up, not a problem: the two buttons are constructed with the
widget as their Qt parent, not with `CertificateListActions` itself â "it
owns its two buttons" is slightly loose, though harmless, since
`QBoxLayout::addWidget()` would reparent them to the widget regardless of
where they started.

`CertificateListWidget.cpp` came down from 566 to **396 lines** â still
over the ~300-line guideline, but the remaining bulk (`reload()` at
~105 lines, the constructor at ~90) doesn't have the same kind of clean,
single-purpose seam the selection-driven actions did. Accepted as shipped
rather than chased further for now; revisit only if either piece grows
into something with a real boundary of its own, the same "watch, don't
split without an obvious seam" call this file has gotten at every prior
size check.

Committed as `95ae54d` and pushed to `origin/main` (`ab2c0b6..95ae54d`).

### Step 12 â Certificate attachments â
Full design in `docs/certificate-attachment-spec.md`, reached only after
correcting two of my own first proposals: initially suggesting the
certificate's attachment slot be shared with an active extension's
document (rejected â the developer's own framing, mirroring step 11's
"an extension never touches the certificate's own data," applies here
too: the real document must stay untouched by an extension exactly like
the real dates do), and initially not accounting for the developer's
requirement to attach a whole folder of files, not just one. The
approved design has **two independent mechanisms**, not one: the
certificate's own attachment (one active row at a time in the new
`certificate_attachment` table, replace-and-archive, the same shape as
`certificate_extension`) and an extension's own document (a single
nullable `attachment_path` column directly on `certificate_extension` â
no archiving needed, since an extension row is already an immutable
historical record the moment it's resolved). Attaching works identically
for a single file or a whole folder; no file-type restriction
(explicitly declined by the developer). Built and independently verified
file-by-file against the spec â both migrations, the new
`core/ManagedFileStore`, the domain struct and naming function, both
repository/storage files in `data/`, the new `service/` layer (the
project's first real use of that folder), both new UI helper classes,
every changed dialog and widget file, `CertificatesModule`, both
`CMakeLists.txt` files, the shared test fixture, and both new test
files â not just from Claude Code's own report. One batch of the
mechanical call-site updates was also spot-checked directly (15 sites in
one file, all correctly threading the new service reference). **No
defects found.**

- `migrations/008_create_certificate_attachment.sql` â the
  `certificate_attachment` table: `id`, `certificate_id` (no FK, the same
  trade-off already made for `endorsement` and `certificate_extension`),
  `relative_path`, standard audit columns, an index on
  `(certificate_id, is_deleted)` supporting the one query shape this is
  ever read by.
- `migrations/009_add_certificate_extension_attachment_path.sql` â one
  nullable `ALTER TABLE` on the already-committed `certificate_extension`
  table, the same shape migration 004 used to add `list_number`.
- `core/ManagedFileStore` (new, in `core/` rather than the certificates
  module, deliberately â any future module needing file storage, the
  Document Management module on this project's own roadmap included,
  should use this directly rather than reinventing it). **The single most
  important correctness requirement in the whole step**:
  `ManagedFileStore::rootPath()` derives the managed data folder from
  `QFileInfo(Database::defaultFilePath()).absolutePath())`, never an
  independent `QStandardPaths` call â directly preventing a repeat of the
  step-7 incident recorded in `CLAUDE.md` Â§10.1, where two different
  resolutions of "the same" folder on the developer's machine were
  actually different files. Read in full and confirmed exactly correct.
  Claude Code's own addition beyond my spec: `setRootPathOverride()`, a
  process-wide override used by both the test fixture (a `QTemporaryDir`
  standing in for the managed folder) and `CLAUDE.md` Â§10.1's throwaway
  data directory â confirmed a sound, justified addition, not scope
  creep. Includes `copyInto()` (file-or-folder uniform, numeric suffix
  only on an actual collision, placed before the extension so the file
  stays openable), `moveToArchive()` (rename, not copy-then-delete, with
  a UTC-timestamp suffix), and `resolveAbsolute()` (an empty input
  returns empty, never the root folder itself â "no attachment" must
  never accidentally open the whole data folder).
- `modules/certificates/domain/AttachmentNaming::buildName()` â the pure
  naming function behind `<No.>_<Name>_<expiry date>`, e.g.
  `15D_Safety_Construction_2027-06-01`, with `_ShortTerm_` inserted before
  the date for an extension's own document. Assembled only from the parts
  actually present (a missing list number or a never-expiring
  certificate simply contributes nothing, rather than a stray
  underscore), sanitised against the Windows-legal filename character
  set (strictest of the three platforms, so one generated name is legal
  everywhere), with a dull "attachment" fallback for the edge case of no
  usable characters at all.
- `modules/certificates/data/CertificateAttachmentRepository` â SQL only,
  never touches the filesystem. `findActiveFor()` mirrors the extension
  repository's scope-filtering join and defensive `ORDER BY created_at
  DESC LIMIT 1`. `attach()` is one call doing both halves of a replace
  (soft-delete the active row, insert the new one) in a single
  transaction â simpler than the extension's separate `start()`/
  `resolve()`, because "replace" is the only operation this table ever
  needs. Refuses an absolute `relativePath` outright, rather than quietly
  storing one that would be wrong on the other side of a sync.
- `modules/certificates/data/CertificateAttachmentStorage` â the
  module's own file-layout convention
  (`attachments/<certificateId>/`, `.../archive/`, `.../extensions/`),
  written down in exactly one place on top of the generic
  `ManagedFileStore`, so the layout can't drift across call sites.
- `modules/certificates/service/CertificateAttachmentService` (new â
  not in my original spec, Claude Code's own addition, confirmed sound):
  the archive-then-copy-then-record sequence lives here because its
  *order* is the rule, and two screens (the list's Attachment menu and
  the renewal dialog) need to run it identically. Filesystem work happens
  before the database write, deliberately â a failure's bounded fallout
  is an orphaned file copy, never a database row pointing at nothing.
- `ui/AttachmentChooser` and `ui/AttachmentSourceField` (new, not in my
  original spec) â the file/folder picker and the reusable "choose a
  document" form field folded into both the renewal dialog and the
  extension dialog, so the two places offering this control behave
  identically rather than two hand-built copies drifting apart.
- `CertificateListActions` gained the Attachment button: one button with
  a three-entry menu (Open Current Attachment, shown only when something
  is actually attached rather than shown disabled; Attach File; Attach
  Folder) rather than three permanent buttons, since attaching is
  occasional and a row of mostly-disabled buttons reads as broken.
- `CertificateExtensionDialog` now takes the whole `Certificate` rather
  than its id and name, since the generated filename needs the
  certificate's number and name. Its document is copied in **before**
  `start()` is called â an accepted orphan-file risk on a failed
  `start()`, consistent with the "filesystem first" failure-direction
  rule above, since nothing has been written to the database yet for the
  dialog to roll back.
- `CertificateEditDialog` (renewal mode only) gained an optional
  attachment section, worded so that leaving it alone is obviously safe
  ("the document already attached stays as it is") â the renewal is the
  moment a new physical document actually arrives, so replacing it
  happens in the same motion, using the certificate's *new* expiry date
  for the generated filename.
- `CertificatesModule` now owns the attachment trio in dependency order
  (repository â storage â service) and hands only the service to the UI.
- 27 unit test suites total (was 25) â two new suites. `tst_ManagedFileStore`
  (12 real test functions) exercises the class with no database and no
  certificate involved at all, including the single most load-bearing
  assertion in the step (`rootPath()` really does come from
  `Database::defaultFilePath()`) and a same-relative-path-different-root
  test proving `CLAUDE.md` Â§6.9 in practice. `tst_CertificateAttachment`
  (16 real test functions) covers all nine of the spec's edge cases â
  first attach, replace-archives-the-old-one, folder attachment, file
  replaced by folder and back, resolving for both kinds, an extension's
  document being completely independent of the certificate's own
  (confirmed: starting or resolving an extension touches zero rows of
  `certificate_attachment`), VESSEL-scope refusal, the replaced row
  surviving soft-deleted, and the relative-path/different-root proof â
  plus the naming function's rules and the list button's enablement/menu
  states. Call-site updates ran across the certificate test suites that
  build a `CertificateListWidget`; one file's 15 sites were spot-checked
  directly and all correctly pass the new `CertificateAttachmentService&`.
  Clean rebuild confirmed: 0 errors, 0 warnings, 211/211 build steps;
  ctest 100% passed.

Judgment calls made (Claude Code's, all reviewed and a decision given
rather than silently accepted):
1. The two additions beyond my literal spec â
   `ManagedFileStore::setRootPathOverride()` and the whole
   `service/CertificateAttachmentService` layer â confirmed sound and
   kept exactly as built.
2. **Scope is checked only at the database-write step, after the file
   has already been copied to disk** (`CertificateAttachmentRepository::
   findActiveFor()` treats an out-of-scope certificate as "nothing
   found" rather than an error, giving the service no earlier signal).
   Claude Code proposed adding an `isInScope()` check as a new first step
   and left the decision to me. **Decision: accepted as-is, not fixed.**
   The real UI can never trigger this â every screen loads the
   certificate through `CertificateRepository::findById()` first, which
   already scope-filters before the attachment flow is ever offered.
   Adding a defensive check for a caller that doesn't exist yet is
   speculative generality for a module with exactly one caller today.
   Revisit if a second caller of the service ever appears â a future
   CSV import or the sync engine writing attachments directly, for
   example.
3. `CertificateListActions.cpp` grew to 319 lines, 19 over the
   ~300-line guideline, in the very step after it was extracted for
   exactly that reason. **Decision: left as shipped, not split again.**
   Forcing a second split for 19 lines right after the first one would
   be churn for its own sake; revisit only if this file is touched for
   an unrelated reason and the seam looks real at that point.

Committed as `04ab243` and pushed to `origin/main` (`6e4907d..04ab243`),
41 files, alongside this `PROJECT-STATUS.md` update, the `CLAUDE.md` Â§5
naming correction, and `docs/certificate-attachment-spec.md`. Later
amended in place to **`fdf2e22`** (tree hash unchanged, `git diff --stat`
against `04ab243` empty â only the commit message bytes changed) once
the BOM below was fixed, and force-pushed before anything else was built
on top of it.

**One real defect this round, caught after the fact rather than during
verification, and taking two tries to actually fix**: the commit subject
originally carried a leading UTF-8 BOM (`EF BB BF`), invisible in the
terminal but a real stray character in `git log`/GitHub/editors. I had
two wrong explanations in a row for it before the real one: back at
step 10 I said `git commit -F` strips a leading BOM from the message
file (wrong â confirmed by reading the actual bytes of `8ba1347`, which
still has one); then last turn I said piping the message into
`git commit -F -` was the reliable fix (also wrong â the developer's
first attempt at exactly that, `2074fc8`, still came out with the BOM,
and was caught and never pushed). The actual source is somewhere in how
PowerShell 5.1 writes a native command's stdin, not `Out-File` and not
the pipe â not fully root-caused, deliberately: the developer stopped
digging once a fix that provably works was in hand, which was the right
call. **What actually works**: write the message file explicitly with
`[System.IO.File]::WriteAllText($path, $msg, (New-Object
System.Text.UTF8Encoding $false))` â the BOM-less overload â verify the
file's own first bytes are `53 74 65 70` ("Step", no `EF BB BF`) before
handing it to git, then `git commit -F $msgFile` as usual. That
file-bytes check is now the thing to actually rely on; neither of my
two "should be fine" claims survived contact with the real bytes.

---

### Attachment addendum â per-vessel folders, Add/Edit attach control, Document & Issue Date columns â
Triggered by manual testing of step 12 itself: the developer raised four
real gaps after actually using it (where files are stored, no way to
attach from the ordinary Add/Edit dialog, no visible indicator of what's
attached, Issue Date missing from this screen). Design discussion
converged on `docs/certificate-attachment-addendum-spec.md`, with three
explicit judgment calls confirmed directly by the developer before any
code was written: a vessel's attachment folder is a **hard requirement**,
not an optional nicety, with **no silent fallback** if it's missing;
changing a vessel's folder **moves its existing documents** rather than
leaving them behind; and the attach control belongs in **both** Add and
Edit, not Edit/Renewal alone. Built and independently verified
file-by-file against the spec â all 40 files `git show --stat` lists for
the final commit, cross-checked line-by-line against what was actually
read, not just against Claude Code's own report. **No defects found.**

One process note worth recording honestly: partway through this
verification I read `CertificateListActions.cpp` without first
re-staging it for this pass, got the stale pre-addendum copy back, and
nearly reported a real-looking defect (a single-argument
`currentAbsolutePath()` call that would have been a compile error
against the new two-argument signature). Caught it myself before
reporting it, re-staged, and the actual current file was correct. Logged
here because it's the same class of mistake `CLAUDE.md` Â§10.1 already
exists to guard against in a different shape â trust the freshly-staged
bytes, not the last thing read.

- `migrations/010_add_vessel_attachment_root_path.sql` â one nullable
  `ALTER TABLE vessel ADD COLUMN attachment_root_path TEXT`. `NULL` means
  "not configured," which is what makes the hard-refusal rule in
  `VesselAttachmentRoots::rootForWriting()` possible with no special-case
  sentinel.
- `core/VesselAttachmentRoots` (new) â the policy class the addendum
  turns on. `rootForWriting()` checks
  `ManagedFileStore::rootPathOverride()` first (keeping every existing
  test's throwaway-directory pattern working unchanged), then the
  vessel's own stored path, returning empty with a friendly
  "set it in Settings" message if neither applies â never a fallback to
  the old installation-wide folder. `resolveForOpening()` is the one
  place that *does* fall back to the legacy location, deliberately, so
  an attachment made before this addendum still opens.
  `changeRoot()` validates (exists, writable, not already holding
  another vessel's `attachments/` folder), moves any existing subtree,
  and only then writes the database column â with a rollback (move the
  files back) if that final write fails, which is Claude Code's own
  addition beyond the literal spec and confirmed sound.
- `core/ManagedFileStore` â `rootPath()` now explicitly documented as
  the pre-addendum location (kept only so an old attachment can still be
  found), with `copyInto()`/`moveToArchive()`/`resolveAbsolute()` all
  taking the root as an explicit parameter instead of calling it
  internally. New `moveTree()`: rename first (same volume), recursive
  copy-then-delete-source as a cross-volume fallback, refuses a
  destination that already exists rather than merging into it, and
  **deliberately reports success if the copy succeeded but deleting the
  source failed** â reasoned that failing here would leave a full copy
  at both ends and make retry permanently impossible. Confirmed sound.
- `core/Vessel.h` / `VesselRepository` â `attachmentRootPath` is stored
  **absolute**, the one deliberate exception to `CLAUDE.md` Â§6.9's
  relative-path rule, with a new `setAttachmentRootPath()` as the only
  method that ever writes it. Deliberately **not** written by the
  ordinary `update()` â confirmed necessary, since `VesselEditForm`
  builds a fresh `Vessel` with this field always empty, so including it
  there would silently blank a vessel's folder on every routine edit.
- `service/CertificateAttachmentService` â gained `VesselAttachmentRoots&`
  as a third collaborator. Both `replaceCurrent()` and
  `addExtensionDocument()` check it as literally the first line of the
  function body, before any repository or storage call â confirmed this
  is what makes the refusal identical across all four attach entry
  points rather than something each screen has to remember to check.
- `ui/CertificateEditDialog` â the attachment section (from step 12,
  renewal-only) now appears in **all three modes**, worded per mode so
  doing nothing is obviously safe in Edit/Renewal ("stays as it is") and
  honest in Add ("no document is attached yet"). On Add, the attachment
  is applied *after* `create()` returns, using the id the repository
  just generated â there is nothing to name a file after until the row
  exists.
- `ui/CertificateListWidget` â two new columns: **Issue Date**, placed
  right after Name per the spec (a plain field, no computed state,
  sorted chronologically via the new `DateItem`); and **Document**, last,
  showing a plain glyph with no filename when something is attached and
  nothing at all otherwise. A single click anywhere in that column opens
  the document with no row selection needed first; every other column
  still ignores a single click, which is what keeps the behaviour
  unambiguous. Lives here rather than in `CertificateListActions`
  because it's driven by *which cell was clicked*, not by *what's
  selected* â the same distinction that already keeps Add Certificate
  out of that class.
- `ui/DateItem` (new) â the same "store the real value alongside the
  display text" pattern as `ListNumberItem`/`StatusItem`, so Issue Date
  (and Survey From/To, which silently gained the same fix) sort
  chronologically instead of as text.
- `app/AttachmentFolderSettings` (new) + `app/SettingsPage` â one row per
  vessel on the Settings screen (vessel name, current folder, a
  "Chooseâ¦" button), built from `VesselRepository::list()` so VESSEL vs
  OFFICE scoping is inherited rather than re-checked. Deliberately
  outside the existing Save button's reach: choosing a folder physically
  moves files the moment it's chosen, which can't share one Save with a
  numeric threshold that only takes effect when clicked.
- `CLAUDE.md` Â§6.9 â wording corrected, with Claude Code's own proposed
  text approved as-is: paths are relative to the vessel's configured
  folder, `attachment_root_path` is named as the one absolute exception
  and why, with a pointer to the addendum spec and a note that there was
  one folder per installation before it.
- 3 new unit test suites (30 total, was 27): `tst_VesselAttachmentRoots`
  (10 functions â the refusal and its message, the override still
  winning over a configured vessel per Â§2.4, all of Â§2.5's
  move/refuse/no-op cases, and a pre-addendum attachment still resolving
  after a folder is configured), `tst_CertificateAttachmentFolders` (11
  functions â the same refusal reached through the service from a bare
  vessel id, the Add/Edit/Renewal attachment section, the Document
  column's mark-only-what's-attached and click-does-nothing-on-empty
  behaviour, and the Issue Date column's chronological sort end to end),
  `tst_AttachmentFolderSettings` (5 functions â one row per vessel in
  OFFICE mode, exactly one in VESSEL mode, the unconfigured/configured
  label text). `tst_ManagedFileStore` gained 4 functions for
  `rootPathOverride()`/`moveTree()`. Test-function count: **307 â 337
  (+30)**, counted directly from the suites (ctest reports 27 â 30
  *suites*, not functions) and cross-checked against the diff.
  **Clean rebuild confirmed from an actually-deleted `build` directory**
  (not an incremental build, unlike this addendum's first pass): 232/232
  build targets, 0 errors, 0 warnings; ctest 100% passed, 30/30 suites.
  Both the full `git show --stat` and the full raw `ctest` output were
  pasted back and read directly rather than taken on trust.

Three script corrections caught by Claude Code, not by me, worth
recording since I handed over a script that would have failed outright:
the generator must be `Ninja`, not Visual Studio/MSVC â this Qt 6.11.1
install is MinGW-built, and MSVC cannot link against it (`CLAUDE.md` Â§2
already pins MinGW/GCC on Windows; I'd simply forgotten it when writing
the rebuild script); `UTF8Encoding` lives in `System.Text`, not
`System.IO` as I'd written it; and `Format-Hex` doesn't exist in
PowerShell 5.1, so the byte check ran through `od` in Bash instead
(itself not a PowerShell command, so that moved to Bash on the second
try too).

Committed as **`93e23c0`** (code, 40 files, 2572 insertions / 216
deletions) and, separately, **`28b45d3`** (the two docs files that were
prepared before `93e23c0` but not included in it: the addendum spec
itself â which `93e23c0`'s own code comments reference by path â and the
manual-test-checklist.md path correction from before this addendum
began). Both confirmed genuine directly from `.git/logs/HEAD` and
`CLAUDE.md`'s actual on-disk content, not from the report alone. Pushed
to `origin/main`, together with the verification write-up commit
`9fac67e` below.

### Attachment addendum 2 â flattened storage, Delete Certificate/Attachment, endorsement edit/delete, nearest-due-date naming â
Triggered the same way the first addendum was: the developer manually
tested the real build and reported one bug (an archived file lost its
extension â `.pdf__archived-20261102T...` rather than
`...__archived-20261102T....pdf`, unopenable from a file browser) and
three feature gaps (the `attachments/<id>/` folder structure created two
unwanted subfolders the developer never asked for; there was no way to
delete a certificate or an attachment at all; endorsements were still
add-only from step 6, with no way to correct or remove one). Design
discussion â including one real misunderstanding on my side, caught and
corrected before anything was built: I initially read "no archive
folder should be" as "stop archiving entirely," a reversal of
`CLAUDE.md`'s "nothing is ever actually deleted" principle for files; the
developer actually meant "no archive *sub*folder *per certificate*,"
i.e. keep archiving but flatten it to one shared folder â converged on
`docs/certificate-attachment-addendum-2-spec.md`. Built, and
independently verified file-by-file against the spec: **all 44 code
files** in the final commit (33 modified, 11 new) read in full,
line-by-line, against both the spec and Claude Code's own 16 stated
judgment calls. **No defects found.**

This addendum deliberately reverses part of step 12's own "nothing is
ever actually deleted" rule for files, on the developer's explicit
instruction: a **replace** still archives the superseded file exactly as
before, but a **delete** (new for this addendum, for either a whole
certificate or a single attachment) now genuinely removes the real file
from disk, with no archive copy â because a delete exists specifically
to correct a mistake, not to record a supersession worth a trail.

- `core/FileTree` (new) â pulled out of `ManagedFileStore.cpp` along a
  real seam (Claude Code's own split, confirmed sound): the pure
  filename/path mechanics â `nameWithMarker()` (the bug fix: inserts the
  disambiguating marker *before* the extension via
  `QFileInfo::completeBaseName()`/`suffix()`, not after it),
  `removeAnything()`, `copyRecursively()`, `isSameOrInside()` â with
  nothing in it that touches a database or a certificate.
- `core/ManagedFileStore` â new `deleteAt()` (a genuine delete, guarded
  by `isContainableRelativePath()` against an absolute path, `.`, `..`,
  or anything starting `../` â the backstop behind `CLAUDE.md` Â§10.1,
  confirmed it cannot be made to resolve to the vessel's whole folder),
  new `entriesIn()` and `moveNamedEntries()` (checks every destination
  name before moving anything, so a vessel's documents can never end up
  split across two folders on a mid-move collision; rolls back
  everything already moved on any failure).
- `core/VesselAttachmentRoots` â new `kMarkerFileName =
  ".ship-management-vessel"`, a hidden file holding just a vessel's id,
  replacing the old "does this folder already contain an `attachments/`
  subfolder" ownership check now that flattening removed the structure
  that check relied on. `changeRoot()` carries the marker with the move
  but never with the documents themselves (confirmed by a passing test
  that was initially a failing one during Claude Code's own development
  â a real gap a test caught, the same class of lesson as the addendum-1
  stale-read note above).
- `modules/certificates/data/CertificateAttachmentStorage` â new shared
  `kArchiveSubfolder = "archive"`, one per vessel rather than one per
  certificate; `replaceCurrent()`/`addExtensionDocument()` now pass an
  empty "the vessel folder itself" sentinel as the destination, which is
  what the flattened layout means in code. New `deleteStored()`.
- `modules/certificates/data/CertificateAttachmentRepository` â new
  `detach()`: soft-deletes the active row with no replacement inserted,
  under the same vessel-scope check `attach()` already uses.
- `modules/certificates/data/CertificateRepository` â new
  `softDeleteWithChildren()`: one transaction, soft-deleting
  endorsements, the active extension, and the attachment row by
  `certificate_id` before the certificate row itself, with a
  zero-rows-affected race check. The *files* are deliberately not
  touched here â that is `CertificateDeletionService`'s job, run
  afterwards, so a failed database write can never find a document
  already destroyed.
- `modules/certificates/service/CertificateDeletionService` (new) â the
  small service that knows the files have to go *after* the rows (the
  opposite order from attaching, and the opposite reasoning, stated the
  same way: a failed delete of the row must not find the file already
  gone). Explicitly, permanently does **not** try to sweep the shared
  `archive/` folder for a deleted certificate's older copies â once a
  file is renamed into that shared folder there is no reliable way back
  from it to the certificate it came from, and guessing from the
  filename would eventually delete somebody else's document. Covered by
  its own test, `archivedCopiesAreLeftAloneWhichIsTheKnownLimitation()`,
  specifically so the gap reads as a decision, not an oversight.
- `modules/certificates/service/CertificateAttachmentService` â
  `replaceCurrent()` lost its `expiryDateForName` parameter and gained a
  private `nameDateFor()` instead, which reads `EndorsementRepository`,
  `CertificateExtensionRepository` and `AppSettingRepository` (three new
  collaborators) to work out which date is soonest. New `deleteCurrent()`
  and `deleteStoredFile()`.
- `modules/certificates/domain/CertificateState` â new `dueDate` field,
  set at exactly the same three call sites `daysLeft` already is (the
  active-extension branch, the outstanding-survey branch, the
  nothing-outstanding branch) â confirmed directly, not just read as a
  comment's claim â specifically so the two can never disagree. This is
  the field the attachment filename now reads: whichever of the
  certificate's expiry, its next annual window, and its next
  intermediate window is soonest, which is the same question the list's
  Days Left column already answers.
- `ui/CertificateAttachmentActions` (new, split out of
  `CertificateListActions.cpp`) and `ui/EndorsementSection` (new, split
  out of `CertificateEditDialog.cpp`) â both real seams, confirmed sound:
  the first is everything about *the document* on the selected row
  (open/attach/delete), the second is everything about *the
  endorsements* recorded against the certificate being edited (now with
  Edit and Delete buttons alongside the existing Add). Object names
  carried over unchanged from before the split, which is how the
  existing tests kept finding them with no changes of their own.
- `ui/CertificateListActions` â new `deleteButton()` and
  `deleteCertificate()`, last in the button row and furthest from Add
  Certificate. Unlike Renew and the extension button, it applies **no**
  never-expires rule and **no** active-extension rule: any certificate
  can have been entered by mistake.
- Endorsement edit/delete â `EndorsementRepository` gained `update()`
  (an ordinary UPDATE onto the same row, never a new one) and
  `softDelete()`, both addressed by the endorsement's own id via a new
  `loadParentOfEndorsement()` helper rather than trusting a
  `certificateId` on the struct, specifically so a correction can't
  silently re-parent an endorsement onto a different certificate.
  `EndorsementEditForm::setEndorsement()` offers a stored survey type
  the certificate no longer requires rather than dropping it â including
  correcting a fixed single-type label that could otherwise still say
  "Annual" while editing an Intermediate row, a late fix from Claude
  Code's own review pass, confirmed correct against its own test.
- 3 new unit test suites (33 total, was 30), counted directly from each
  file's `private slots:` block rather than taken from the report:
  `tst_CertificateAttachmentNaming` (7 test functions, plus `init`/
  `cleanup` â the nearest-due-date rule against the pure domain function
  directly, both ways the annual/intermediate race can go, the
  active-extension case, and the "computed once, never renamed" rule),
  `tst_CertificateDeletion` (12 test functions â covering both delete
  actions against every case in the spec's Â§9, including the accepted
  archive limitation and the vessel-scope refusal), `tst_EndorsementEditDelete`
  (12 test functions â the repository, the form, and the section,
  including the stored-type-no-longer-required case for both the combo
  and the single-type label). The remaining growth behind the overall
  **337 â 380 (+43)** test-function count comes from new functions added
  to the 5 modified suites (`tst_ManagedFileStore`,
  `tst_VesselAttachmentRoots`, `tst_CertificateAttachment`,
  `tst_CertificateAttachmentFolders`; `CertificateTestSupport.h` is
  shared fixture code, not a suite of its own).
  **Clean rebuild confirmed from an actually-deleted `build` directory**:
  254/254 Ninja build steps, 0 errors, 0 warnings; ctest 100% passed,
  33/33 suites. The one wrinkle, caught and explained by Claude Code
  rather than by me: the rebuild script I handed over omitted
  `-DCMAKE_BUILD_TYPE=Debug`, so this particular clean build was
  unconfigured (closer to Release â `QT_NO_DEBUG` defined, no `-g`) rather
  than Debug like the previous two rounds. Accepted as still valid:
  `QVERIFY`/`QCOMPARE` are ordinary runtime checks unaffected by
  `QT_NO_DEBUG`, the codebase has zero `Q_ASSERT` calls anywhere, and the
  project's one `static_assert` is compile-time regardless. Not redone;
  the build-type flag goes back into the rebuild script template for
  next time. Both the full Ninja build log and the full raw `ctest`
  output were pasted back and read directly, as was `git status` before
  and after the commit.

Committed as **`e0c4db7`** (45 files â 33 modified, 11 new code files,
plus the spec doc â 4501 insertions / 640 deletions). Pushed to
`origin/main`, together with the verification write-up commit `1463028`
below, and in turn with both rounds that followed it.

### Survey deadline fix â Days Left and attachment naming always count to window close â

Triggered by the developer manually testing the refreshed addendum-2
build: a certificate whose annual survey window hadn't opened yet had
its attached file named after the date the window *opens* â a year or
more before any real deadline. Diagnosed as original step 6/11 logic
(`CertificateState::dueDate`/`daysLeft` switched between the window's
opening and its closing date depending on whether today was before or
after the opening), not an addendum-2-only bug â addendum 2's
`nameDateFor()` just started reading the same field, which is what
surfaced it. Confirmed with the developer before writing anything: the
window's **close** is the real deadline (the last day the survey can
still be done); the opening is a heads-up, which is what should still
drive `SurveySeverity`/the colour, not the number.

Spec: `docs/certificate-survey-deadline-fix.md`.

- The entire production change is one line, in `CertificateState.cpp`'s
  outstanding-survey branch: `dueDate` is now unconditionally
  `reported.window.closes`, dropping the old before/after-opening
  ternary. The two branches around it (active extension, nothing
  outstanding) were already correct and untouched.
- `CertificateState.h`'s `dueDate`/`daysLeft` comments rewritten to state
  the single rule â a fix Claude Code made on its own initiative, beyond
  what the spec required, and confirmed correct against its own
  description.
- Three test functions changed, not the two the spec named â Claude
  Code's full read of `tst_CertificateAttachmentNaming.cpp` (as the spec
  specifically asked for, rather than a blind find-and-replace) turned up
  a third: `anAlreadyAttachedFileIsNotRenamedWhenTheScheduleMoves()`,
  which really was exercising the pre-opening case and needed the same
  change. `theIntermediateWindowWinsWhenItIsTheOneDue()` was checked and
  confirmed to need no change, since today is already inside that window
  in that test either way.
- `tst_CertificateStateSurvey.cpp`: one function changed
  (`daysLeftAlwaysCountsToTheWindowClose()`), with an explicit `!= 10`
  regression guard proving the fix actually changes behaviour rather
  than merely restating a weaker assertion.
- `tst_CertificateListStatus.cpp`: one function changed
  (`upcomingSurveyWindowIsShownLongBeforeItOpens()`);
  `tst_CertificateListWidget.cpp` needed no change (its only Days Left
  reference is the column header text) â both confirmed by direct search
  rather than assumption, per the spec.
- `certificate-control-spec.md` Â§4.4 rewritten to the single
  always-counts-to-close rule; `certificate-attachment-addendum-2-spec.md`
  Â§7 given a correction note rather than a rewrite, preserving its
  "single source of truth" bullet.
- **Verified independently, file by file**: all 7 changed files (2
  production, 4 test, 2 docs â `tst_CertificateListWidget.cpp` needed no
  change) read in full. Zero defects found.
- Full clean rebuild + `ctest` run as part of Claude Code's own report;
  no separate ritual re-requested, since the change was small, isolated,
  and already proven both ways â before/after, with the exact numbers
  the spec predicted (273 â ~455 days on the certificate that surfaced
  the bug).

Committed as **`95739fd`** (7 files) and pushed.

### InstallationContext storage fix â held by value, not by reference â

A separate, real bug surfaced as a side effect of the deadline-fix
round: every class taking an `InstallationContext` in its constructor
stored it as a `const InstallationContext&` member, which dangles the
instant a caller passes a temporary â the normal way to construct one
(`CertificateRepository repo(db, officeContext());`). Survives an
unoptimised build because the stack slot usually still holds the old
bytes; breaks under `-O2`, where the slot is reused. This had already
caused a real Release-build crash in `tst_CertificateAttachmentNaming`
and silently-wrong VESSEL-mode scope filtering in two other suites,
found and only partially fixed in an earlier, untracked round (the
shared `AttachmentFixture` properly fixed; `tst_AttachmentFolderSettings.cpp`
and `tst_EndorsementEditDelete.cpp` each had only one call site of
several patched).

Two options were weighed: naming a local at each of the ~50 affected
test call sites (mechanical, test-only), or changing every affected
class to hold the context by value instead (a small production change).
Chose the latter â `InstallationContext` is immutable with no setters,
so copying it is free of consequence, and it closes the whole backlog at
the type boundary rather than relying on every future caller
remembering the lifetime rule, which this very round's history showed
doesn't reliably hold.

Spec: `docs/installation-context-storage-fix.md`.

- The grep the spec asked for (don't trust the "7 repositories" estimate)
  turned up **8** classes: the five repositories named in the spec
  (`VesselRepository`, `CertificateRepository`, `EndorsementRepository`,
  `CertificateExtensionRepository`, `CertificateAttachmentRepository`)
  plus three non-repository classes with the identical bug shape â
  `VesselDetailPage`, `CertificateAlertProvider`, `CertificatesModule`.
  None of the three had ever actually hit the bug in production (each is
  constructed once, from something that outlives it), but the hazard was
  identical.
- Each class's constructor signature is unchanged (`const
  InstallationContext&` parameter, as `CLAUDE.md` Â§9 asks for passing);
  only the member's own type changed, from reference to value. Every
  header needed its forward declaration of `InstallationContext`
  replaced with a real `#include`, since a value member needs the
  complete type.
- The explanatory comment lives once, on `InstallationContext` itself,
  with a one-line pointer at each of the 8 members â chosen over 8
  copies of the same five-line rationale.
- The two partially-fixed test files from the earlier round were
  reverted to their original, pre-that-round form rather than finished
  off call-site by call-site: this makes the fix in each repository the
  thing being tested (the exact code that crashed in Release now
  passes), and avoids leaving 1-of-5 and 1-of-11 call sites looking
  specially correct for no remaining reason.
- A fourth stale comment, outside the spec's own list â in
  `tst_CertificateAttachmentNaming.cpp`, committed during the
  deadline-fix round â asserted the now-false claim that repositories
  store the context by reference. Found and corrected by Claude Code's
  own sweep, not the spec.
- One process note: a first attempt to edit the three near-identical
  repository headers with a scripted `perl -0pi` pass double-encoded
  their existing UTF-8 `Â§` characters (`Â§5` â `ÃÂ§5`). Caught in
  verification, the three files reverted and redone as ordinary edits; a
  follow-up grep for `Ã`/`Ã¢â¬` across `src/` and `tests/` came back clean.
- **Verified independently**: all 13 changed files (9 production, 4
  test) read in full against the report's claims. Confirmed, via the
  files' own timestamps on disk rather than the report, that exactly 13
  files were touched â correcting the report's own first count of "11."
- Full clean rebuild in both Debug and Release from an actually-deleted
  `build`/`build-release`, `ctest` 33/33 in both. The three
  originally-affected suites re-run individually in Release and
  confirmed passing while constructing straight from a temporary â direct
  proof of the repository fix, not a workaround: `tst_CertificateAttachmentNaming`
  (previously `SEGFAULT 0xC0000005`), `tst_AttachmentFolderSettings`
  (previously returned 2 vessels, expected 1), `tst_EndorsementEditDelete`
  (previously read another vessel's row).

Committed as **`ad76f4c`** (13 files: 11 code + the two spec docs for
this fix and the deadline fix, both of which had been referenced by
name in earlier commits â `95739fd` included â without ever being added
themselves; 389 insertions / 40 deletions) and pushed (`95739fd..ad76f4c`).

### Step 13 â CSV import/export & PDF export â

Per `CLAUDE.md` Â§11's build order. Design discussion held first, over
several rounds: CSV before `.xlsx` (reconfirmed), import/export scoped
to one selected vessel rather than the whole fleet, available in **both**
installation modes rather than office-only, and PDF export added to the
step's scope at the developer's request â a simple current-state
statement for handing to a third party (a surveyor, a port state
inspector), not the fuller reporting step `CLAUDE.md` Â§11 still has
planned separately as step 14.

Spec: `docs/certificate-import-export-spec.md`. Went through two real
revisions before implementation, both worth recording because of what
they changed:

- **v1.0 â v1.1, a real design defect, caught by Claude Code's own
  review of the spec before writing any code.** v1.0 specified
  `Last Annual Survey`/`Last Intermediate Survey` as single-date
  columns. `SurveySchedule::evaluateAnnual()` matches each anniversary
  to the *earliest* still-unclaimed endorsement of the matching type, in
  date order â so a single "most recent" date for a certificate that is
  mid-cycle (several annuals already done, more still to come) would be
  claimed by the *first* anniversary, leaving every earlier one to come
  back falsely `Overdue`, with a fabricated "completed late" note
  invented from a date that was never actually that anniversary's own
  survey. Verified directly against `SurveySchedule.cpp` before
  accepting the correction. Fixed in v1.1 by replacing both columns with
  semicolon-separated date lists â `Annual Surveys`, `Intermediate
  Surveys` â so an import feeds the real survey history into the exact
  matching logic live data entry already uses, with no special case.
  `tst_CertificateCsvImportSurveys.cpp`'s
  `asingleMostRecentDateWouldHaveReportedTheSameShipOverdue()` proves
  the regression directly, as a counterfactual against the same
  certificate the positive test uses.
  - The same review surfaced roughly a dozen smaller corrections, all
    independently verified against the actual source before being
    accepted: `findById()` is unscoped in OFFICE mode, so row-matching
    had to go through `list(vesselId)` instead, never `findById()`; no
    callable validator existed before `create()`/`update()` (`validate()`
    was private, and the dialog never called a separate one), which the
    preview screen needs; the CSV dialect, header-matching rules, and a
    missing cross-field rule (blank expiry paired with a survey flag)
    were all unspecified; `previous_certificate_id` doesn't exist as a
    column at all, not merely "out of scope"; `list()` sorts by name, not
    by list number, so export has to sort explicitly; and the PDF needs
    more collaborators than first named (see below).
- **My own spec undercounted the PDF's collaborators.** v1.1 said four
  repositories (`CertificateRepository`, `EndorsementRepository`,
  `CertificateExtensionRepository`, `AppSettingRepository`).
  `CertificateReportBuilder` correctly takes a fifth, `VesselRepository`,
  for the vessel name and IMO in the heading â content the spec itself
  required but didn't connect to the collaborator count. Caught in my
  own verification of the implementation, not by Claude Code; the code
  was right, the spec's own list was inconsistent with itself.

Implementation, verified independently and file by file against the
actual source (not taken from the report):

- `validateCertificate()`/`validateEndorsement()` extracted from the two
  repositories' private `validate()` methods into
  `modules/certificates/domain/CertificateValidation.h/.cpp`, moved
  verbatim, each repository's own `validate()` now one line delegating
  to the domain function. This is what lets the import preview ask
  "would this be accepted" without attempting a write, and it's the only
  change to existing production *rules* in this step â confirmed no
  rule's behaviour changed, only where it lives.
  - Claude Code additionally extracted `validateEndorsement()`, not just
    `validateCertificate()` as the spec's own wording emphasised, because
    Â§6's "preview validates a survey date exactly as the Add Endorsement
    dialog would" needs it too â caught by Claude Code's own test, which
    found a survey dated before its certificate's issue date previewing
    as importable before the fix. Correct call; the spec's emphasis was
    just on the certificate side, not a scope boundary.
- `CertificateRepository::listDeletedIds()` â a new, scope-filtered
  repository method (identical filter to `list()`), added because
  neither `list()` nor `findById()` can answer "was this id here and
  deleted," which the "New (previously deleted)" preview outcome needs.
  A genuinely new repository method the spec didn't anticipate by name,
  but it doesn't contradict anything the spec promised about
  `EndorsementRepository` specifically.
- `core/CsvFile.h/.cpp` â a hand-rolled RFC 4180 reader/writer (Qt ships
  none), CRLF + UTF-8 BOM on write, CRLF-or-LF and optional BOM on read.
  Placed in `core/`, not the certificates module, on the same test
  `CLAUDE.md` Â§5 already uses elsewhere: a CSV file is not a certificate
  idea, and the modules still to come (spares, purchasing) will want
  tabular I/O of their own.
- `core/TransactionScope.h` â a small header-only RAII transaction
  (commit-or-rollback-on-scope-exit), for the one case in this module
  where two repositories have to succeed or fail together and neither
  owns both tables. Also core, for the same reason as `CsvFile`.
- `modules/certificates/service/`: `CertificateCsvValues` (cell-level
  codecs: dates, booleans, the semicolon date-list syntax),
  `CertificateCsvFormat` (the column list, header mapping, row
  parsing), `CertificateCsvFileChecks` (the two whole-file refusals â
  Vessel IMO mismatch, duplicate Id â run before any row is parsed),
  `CertificateCsvExporter`, `CertificateCsvImporter` (holds a
  `QSqlDatabase&` solely for the `TransactionScope` around its write
  loop; issues no SQL of its own, every write goes through
  `CertificateRepository`/`EndorsementRepository`), and
  `CertificateReportBuilder` (the PDF statement, `QTextDocument` +
  `QPrinter`, per `CLAUDE.md` Â§2 â landscape A4, generation date/time in
  the heading).
- `modules/certificates/ui/`: `CertificateIoActions` (the three
  buttons â Import CSV, Export CSV, Export PDF â gated only on "a
  vessel is selected," in both installation modes, split out of
  `CertificateListWidget` along the same seam `CertificateListActions`
  already uses) and `CertificateImportPreviewDialog` (the mandatory
  dry-run preview; blocked entirely while any row is Invalid; per-row
  overwrite tick defaulting to unchecked/skip).
- Row-matching confirmed to go through `list(vesselId)` read once into
  memory, never `findById()` â closes the cross-vessel corruption risk
  the spec review flagged, and reads directly on why the "no foreign
  key on `certificate.vessel_id`" trade-off (see "Decisions confirmed
  by the developer") stays low-risk: import never bypasses the
  repository's own scope checks to reach the table directly.
- `CertificateState.h/.cpp` gained `displayStatusLabel()`, the status
  text pulled out of `StatusItem` (which now just delegates to it) so
  the PDF statement â built in the service layer, which can't include a
  `ui/` header â shows the same words as the screen from one shared
  source rather than a second copy.
- Two new files split to stay under `CLAUDE.md` Â§9's ~300-line
  guideline before they were ever committed: `CertificateCsvFormat.cpp`
  (would have been 355; the cell codecs became `CertificateCsvValues`,
  now 286/75) and `CertificateCsvImporter.cpp` (would have been 382; the
  whole-file refusals became `CertificateCsvFileChecks`, now 297/74).
  Both confirmed at those exact line counts directly, not taken from
  the report.
- **A reporting discrepancy, caught in verification, not a code
  defect.** The implementation report claimed "seven suites registered,
  six with migrations." Counted the actual `ship_add_migrations()` calls
  in `tests/CMakeLists.txt` directly: it's five, not six â
  `tst_CsvFile` and `tst_CertificateCsvFormat` correctly have none,
  since both test pure functions with no database. The code is right;
  the sentence describing it undercounted by one, the same shape of
  small miscount as the "11 vs. 13 files" one two rounds ago.
- **Verified independently**: every new and changed production file
  read in full against the actual source on disk â the importer, the
  format/value/file-check trio, the exporter, the report builder, both
  new UI classes, both repository `validate()` delegations, the new
  `listDeletedIds()` method, `CertificateState`/`StatusItem`'s label
  move, `CertificatesModule`'s wiring, `CertificateListWidget`'s new
  button row and constructor, and both `CMakeLists.txt` files. The
  central design fix was verified two ways: by reading
  `CertificateCsvImporter.cpp`/`CertificateCsvFormat.cpp` directly, and
  by reading `tst_CertificateCsvImportSurveys.cpp`'s mid-cycle test and
  its counterfactual, which exercises the exact regression the fix
  exists to prevent.
- Full clean Debug + Release rebuild and `ctest`, both reported
  40/40 passing (118 new test functions across 7 new suites, 33
  pre-existing suites unchanged) â taken from Claude Code's own report,
  not independently re-run, since the file-by-file read above already
  covered the part of the report most likely to be wrong (the design
  itself) rather than the part a test run would catch (whether it
  compiles and the assertions hold).
- One small, optional polish item, not acted on: `TransactionScope::commit()`
  marks the transaction closed (`m_open = false`) before calling
  `QSqlDatabase::commit()`, so if the underlying commit itself fails,
  the destructor never attempts a rollback, leaving the transaction's
  real state with the driver ambiguous. Rare in practice â `commit()`
  failing at all against a local SQLite file is already an edge case the
  importer surfaces as an error â but worth a one-line fix (check the
  commit's own result before clearing `m_open`) if this class gains a
  second caller.

Not committed yet at the time of writing â this entry was prepared
alongside the verification above so it can go into the same commit as
the code, per the project's usual practice of committing the status
update together with the step it describes.

---

### Certificate list usability fixes â resizable columns, multi-select bulk delete, placeholder issue date on import â

Three fixes raised by the developer after real use of the second
(work-laptop) install: dragging the Name column did nothing useful, since
the old Stretch mode split the header evenly and clipped long certificate
names with no way to see the rest; cleaning up a duplicate import (caused
by re-importing an edited copy of the *original* hand-built file rather
than a freshly exported one â expected behaviour of `create()` always
minting a fresh id, not a bug) meant deleting rows one at a time; and a
CSV row with no real issue date blocked the whole file rather than being
handleable. The third started as an ad hoc fix â three rows in the
developer's own import file were hand-patched with a flagged `1990-01-01`
placeholder rather than excluded â and was generalized into an opt-in
checkbox during this round's design pass.

Spec: `docs/certificate-list-usability-fixes.md`.

Implementation, verified independently, file by file, against the actual
source, not taken from the report:

- **Â§1 Column widths.** `CertificateListWidget`'s header resize mode
  changed from Stretch to Interactive, with `setStretchLastSection(true)`
  so widening the window doesn't leave dead space after the last column.
  Starting widths changed too â Name now gets 320px, previously an equal
  share with every other column. New `TableHeaderSettings.h/.cpp`
  (62/79 lines) wraps `QHeaderView::saveState()/restoreState()` behind a
  `QSettings` key (`ui/certificateList/headerState`), connecting
  `sectionResized`, `sectionMoved`, and `sortIndicatorChanged` all to
  `save()`. Sequencing confirmed directly: `restore()` runs, then the
  hardcoded `list_number`-ascending default is applied, then
  `startSaving()` begins â in that order, so a returning user's own
  layout wins over the fresh-install default, and restoring never fires
  the header's own signals back into a half-applied save.
  - A real consequence, surfaced by Claude Code's own review rather than
    asked for by the spec: `saveState()` carries the sort column in the
    same blob as the widths, so a user's last manual sort now persists
    across restarts too, quietly superseding step 7's "`list_number`
    ascending, always" default. Raised as an open question; the
    developer's call was to keep it â sort behaves exactly like column
    widths, "however I left it is what I get back" â rather than force
    the hardcoded default every launch. `docs/certificate-crud-spec.md`
    Â§8.2 is now corrected to describe this (see "Decisions confirmed"
    below).
- **Â§2 Multi-select + bulk delete.** `CertificateListWidget`'s selection
  mode changed from `SingleSelection` to `ExtendedSelection`. New
  `CertificateSelection.h/.cpp` (52/85 lines): five free functions, with
  the one rule that matters sitting in exactly one place â
  `singleRow()` returns -1 for zero selected *or* more than one
  selected, treating "ambiguous" exactly like "none." That rule alone is
  what disables Renew, the extension button, and (see below) Attachment
  the moment a second row is picked, with no separate check at any call
  site. New `CertificateBulkDeletion.h/.cpp` (56/39 lines): a
  best-effort loop over `CertificateDeletionService::deleteCertificate()`,
  deliberately with **no outer transaction** â `softDeleteWithChildren()`
  already transacts per certificate and SQLite has no nested
  transactions, so one certificate failing doesn't block the rest. New
  `CertificateDeleteActions.h/.cpp` (90/245 lines): resolves the
  selected ids, falls back to the existing single-certificate
  confirmation wording (byte-identical) when exactly one certificate is
  selected, otherwise a capped bullet list (10 names) with the combined
  survey count across all of them, then a capped summary (10 lines)
  only when something actually failed or left an attachment file
  behind.
  - **A real gap in my own spec**, caught by Claude Code's own review
    before implementing, not by me. The spec said Renew, the extension
    button, and Attachment "already go through these helpers," implying
    Attachment needed no change. It didn't: `CertificateAttachmentActions`
    kept its own private, unshared "first selected row" lookup, which
    would have stayed enabled through a multi-select and silently acted
    on an ambiguous row. Fixed by pointing it at the same
    `CertificateSelection::singleCertificateId()`, with its own
    regression test. Verified directly:
    `CertificateAttachmentActions::selectedCertificateId()` now calls
    `CertificateSelection::singleCertificateId(m_table)` rather than any
    private lookup of its own.
- **Â§3 Placeholder issue date on import.** New
  `CertificateIssueDatePlaceholder.h/.cpp` (60/61 lines): `date()`
  returns `1990-01-01`; `noteFor()` **prepends** a flagged sentence to
  any existing notes rather than appending, since it's the first thing
  anyone opening the certificate needs to see; `applyIssueDatePlaceholder()`
  re-parses every row with the rule on or off and restores
  `outcomeIfValid`, never re-querying the database. `CertificateCsvFormat::parseRow()`
  gained an `allowPlaceholderIssueDate` parameter (default `false`, so
  every existing caller is unchanged); confirmed directly that the
  placeholder is applied immediately after the Issue Date cell's own
  malformed-date check and *before* every downstream rule (the Expiry
  Date check, the boolean columns, the survey-date-list validation) â
  so the no-expiry-with-a-survey rule and the "a survey cannot predate
  the certificate" check both judge the placeholder date rather than a
  date the import is about to overwrite. `CertificateImportRow` gained
  `cells` and `outcomeIfValid` (computed unconditionally, before the
  valid/invalid branch, so it stays meaningful even for a currently
  Invalid row); `CertificateImportPreview` gained `vesselId` and
  `columnIndex`, both kept so the preview dialog's checkbox can
  re-evaluate every row without re-reading the file or touching the
  database again. `CertificateImportPreviewDialog`'s
  `placeholderToggled()` reads the user's overwrite ticks back first
  (`applyTicks()`) before the table is rebuilt underneath them, so
  toggling the checkbox never silently resets a decision the user
  already made.
- `CertificateListActions.cpp`, over the `CLAUDE.md` Â§9 guideline since
  step 12, is **resolved** â down to 224 lines, since
  `CertificateDeleteActions` was split out of it for this round's own
  reasons. `CertificateListWidget.cpp` grew again, 510 â **554 lines**,
  for the header-settings wiring and the `ExtendedSelection` change;
  still the single most over-guideline file in the project (see
  "Outstanding technical debt" below). `CertificateCsvFormat.cpp` (302)
  and `CertificateCsvImporter.cpp` (311), both already over the
  guideline before this round, did not grow enough to need a further
  split â confirmed at these exact counts directly.
- **Verified independently**: every new and changed production file â
  `TableHeaderSettings`, `CertificateSelection`, `CertificateBulkDeletion`,
  `CertificateDeleteActions`, `CertificateIssueDatePlaceholder`, the
  modified `CertificateCsvFormat`/`CertificateCsvImporter`,
  `CertificateImportPreviewDialog`, `CertificateListWidget`,
  `CertificateListActions`, and `CertificateAttachmentActions` â read in
  full against the actual source, including the specific line-count
  claims above. Both `CMakeLists.txt` files confirmed to register all
  six new production files and all three new test suites
  (`tst_CertificateListColumns`, `tst_CertificateBulkDelete`,
  `tst_CertificateImportPlaceholder`), each with its own
  `ship_add_migrations()` call. The three new test files' own content
  was not independently read line-by-line â taken on the strength of
  the reported 43/43 passing suites, since a `CMakeLists.txt` entry
  naming a `.cpp` that doesn't exist is a hard configure error, not a
  silent gap.
- Full clean Debug + Release rebuild and `ctest`, both **43/43
  passing** â the Debug safety-check pass before committing reported
  `ninja: no work to do` (confirming no production code had changed
  since the clean build) ahead of the 43/43, and the subsequent clean
  Release rebuild reported 325/325 targets with zero warnings ahead of
  its own 43/43.
- Committed as **`5bf6905`** (29 files: 14 new, 15 modified; 2261
  insertions, 162 deletions) â body covers each of the three fixes with
  its reasoning, the sort-persistence consequence, the multi-select
  rule, the Attachment-button gap and fix, the no-outer-transaction
  call, and why the placeholder is applied during parsing rather than
  to an already-rejected row.

Two small items raised during this round were resolved directly, not
through Claude Code, since neither is production C++ code:

- The untracked `Claude outputs/` folder (two hand-built CSVs carrying
  real fleet data, ~85KB) was not in `.gitignore` and one `git add -A`
  away from permanent git history. Added directly:
  `Claude outputs/` with an explanatory comment. Confirmed afterwards,
  via `git check-ignore -v` and `git ls-files | grep -ci "claude outputs"`
  (0), that nothing from it is tracked. Committed separately as
  **`7a32168`**, deliberately apart from `5bf6905`, so this piece of
  repo hygiene stays findable on its own rather than buried in an
  unrelated feature commit. Pushed `ad2a62d..7a32168`.
- `docs/certificate-crud-spec.md` Â§8.2 amended directly to document the
  sort-persistence consequence above, since it's a documentation
  correction rather than a code change â see "Decisions confirmed by
  the developer" below for the exact wording's intent.

Release rebuilt and redeployed after both commits: `build-release/`
deleted outright and reconfigured from nothing (not an incremental
build), 325/325 targets, zero warnings, 43/43 Release suites passing.
`dist/ShipManagement/` refreshed in the order that matters â the fresh
exe copied over the old one *before* `windeployqt --release
--compiler-runtime` ran, not after, confirmed byte-for-byte (`cmp`)
against the build output before deploying. The stale-exe trap from the
first Release build would have bitten again otherwise: what was already
in `dist/` was the 3 Nov exe, 50,521 bytes smaller than this round's.
`ShipManagement.exe` is now **1,307,740 bytes**, dated **2026-11-09
12:23:58** (local time on the dev machine) â confirmed directly from
the file on disk, not taken from the report. 62 files, 70MB total;
`platforms/qwindows.dll`, `sqldrivers/qsqlite.dll`, and
`Qt6PrintSupport.dll` all present. Not launched, for the same Â§10.1
reason as the first Release build: the live database's real `%APPDATA%`
path is still ambiguous for a process launched from outside a human
double-click. The developer's manual check on the work laptop should
confirm the Name column can be widened and the width survives a
restart, and that selecting two certificates greys out Renew, the
extension button, and Attachment while Delete stays live.

---

### Certificate list number â prefixed codes (`S1`, `P.6`, `EU.9`, â¦) â

Raised by a real bulk import, not a hypothetical: the developer's first
attempt to import V UNO's corrected certificate list, now carrying real
exported ids and the developer's own reference numbers, rejected exactly
60 of 247 rows â every one of them for the identical reason. The
developer's company reference document, the **S-14 Monthly Certification
Status Report** (fleet-wide, not vessel-specific), uses eight prefixed
annexes alongside the plain `1`â`169` the "No." field already handled:
`S1`â`S19` (Statements), `P.1`â`P.48` (Plans and Documents), `EU.1`â`EU.9`
(EU Directives), `US.1`â`US.12` (USA Federal), `USCA.1`â`USCA.4`
(California), `USAL.1`â`USAL.2` (Alaska), `PC.1`â`PC.2` (Panama Canal),
`IS.1`â`IS.2` (Israel). Not every vessel carries every annex, but the
numbering scheme itself is the company's fixed standard.

**Decided with the developer, not assumed:** the sort order groups by
prefix in the S-14 sheet's own section order (a fixed priority list, not
alphabetical â alphabetical would put California before Alaska before
Panama; the sheet doesn't), and scope is the format/sort fix only â no
pick-list or catalogue of the sheet's ~200 entries anywhere in the app.
That second point matters on its own: it keeps this change from quietly
reopening the "no shared `certificate_type` table" decision from step 5,
which was rejected for exactly the reason a catalogue feature would have
revived â different vessels legitimately need different rules for what
looks like the same certificate.

Spec: `docs/certificate-list-number-prefix-spec.md`, cross-referenced from
`certificate-crud-spec.md` Â§8.2.

Implementation, verified independently against the actual source before
either commit, not taken from the report:

- `CertificateListNumber::pattern()` (`domain/Certificate.h/.cpp`) widened
  from `(?:[0-9]+[A-Za-z]*)?` to `(?:(?:[A-Za-z]{1,6}[.]?)?[0-9]+[A-Za-z]*)?`
  â an optional 1â6 letter prefix, with or without a trailing dot matched
  exactly as the sheet writes it (`S1` has none, the rest do), then digits,
  then optional trailing letters, still fully optional so blank stays
  valid. Shared verbatim by the live `QRegularExpressionValidator` on
  `CertificateEditForm`'s `m_listNumberEdit` â confirmed directly that call
  site needed no edit of its own, exactly as the spec predicted, because
  that sharing is the whole reason the rule lives in the domain.
- `splitListNumber()` rewritten around one anchored regex with three
  captures (prefix, digits, trailing letters), replacing the old
  leading-digit-count loop, which could no longer assume position 0 is a
  digit. The prefix is normalised for comparison only â uppercased, dot
  stripped â so `p.6`, `P6`, and `P.6` are one certificate for ordering
  purposes while all three remain valid to type and are stored exactly as
  written, the same call already made for `3a`/`3A`.
- New `groupOrder()`: the fixed nine-entry list (plain, `S`, `P`, `EU`,
  `US`, `USCA`, `USAL`, `PC`, `IS`) matching the sheet's own section order.
  `groupRankOf()` falls back to "after every known group" for anything not
  on the list, so a ninth annex the sheet doesn't have yet is never lost or
  rejected â it sorts at the bottom until the list is updated, which is the
  one place this spec needs revisiting if that happens. `lessThan()` now
  compares blank â group rank â prefix (the tiebreak two unknown prefixes
  need, since they share one rank) â number â letters.
- `CertificateValidation.cpp`'s error message reworded to describe the
  prefix and give a real example from each shape (`15, 3A, 15D, S1, P.6,
  EU.9`).
- New migration **`011_widen_certificate_list_number_check.sql`** (136
  lines) â migration 004 is already applied and committed and is never
  edited (`CLAUDE.md` Â§6.6; `MigrationRunner` enforces this itself by
  checksum), and SQLite cannot `ALTER` a `CHECK` in place, so this is the
  standard rebuild: a new table with every column from 003+004 in the same
  order, an explicit column-by-column `INSERTâ¦SELECT` (never relying on
  the two tables happening to agree on column order), drop, rename,
  `ix_certificate_vessel` recreated. **This is the first migration in the
  project that rewrites an existing table rather than only creating one or
  adding a column.** Verified independently that no table references
  `certificate` with a `FOREIGN KEY` â checked `endorsement`,
  `certificate_extension`, and `certificate_attachment`'s own migrations
  directly, all three deliberately omit the `REFERENCES` clause for
  reasons already on record â so the drop-and-rename cannot cascade into a
  child table.
- The new `CHECK` is **deliberately looser than `isValid()`**, not a
  translation of it: SQLite's `GLOB` has no repetition counts and no
  alternation, so "1â6 letters, optional dot, digits, optional letters" as
  one reliable pattern isn't expressible. It checks only what `GLOB` can
  express dependably â letters/digits/dots only, at most one dot, at least
  one digit â the same "defence in depth, the inner layer is the one that
  actually matters" reasoning already used for `certificate.vessel_id`
  having no foreign key. Logically, this is **strictly** looser than the
  old `CHECK`, not merely different: anything the old rule admitted was
  letters-and-digits-only starting with a digit, which necessarily has
  zero dots and at least one digit â so no row stored anywhere, on either
  machine, can be blocked by this migration. That reasoning, not just the
  empirical proof below, is what makes the work-laptop database provably
  safe even though it was never directly inspected.
- **The migration proven twice**, against real data, through the project's
  actual `MigrationRunner` rather than hand-run SQL â not against an empty
  schema either time:
  - Against a throwaway copy of the **dev machine's** live database (743
    certificates, 7 vessels, 37 endorsements): row count unchanged, every
    row identical field-for-field across all 23 columns via `QSqlRecord`
    rather than a named list, column names/order identical,
    `ix_certificate_vessel` recreated, `PRAGMA integrity_check = ok`, no FK
    violations, the new codes all accept, the old rejects (`15-D`, `P..1`,
    `ABC`, `'15 D'`) still reject, and a second run applies nothing
    (checksum no-op). Source file confirmed byte-identical and untouched
    afterward (417,792 bytes, same mtime, before and after); the copy was
    then deleted since it held real fleet data.
  - A **portable proof kit** (`dist/migration-proof-kit/`, deliberately
    under the already-`.gitignore`d `dist/`) built so the developer can run
    the identical proof against the **work laptop's** own database, not
    just take the dev machine's word for it. Two real hazards were caught
    and fixed during the kit's own rehearsal, not left for the developer to
    hit cold: the `.bat` couldn't find its own exe because Windows doesn't
    always search the current directory (fixed with `%~dp0` absolute
    paths), and pointed at an empty or wrong file, the harness printed a
    wall of `FAIL` lines that read as though the migration had destroyed
    something â two guards (no `certificate` table; already at version 11+)
    now stop with one plain sentence and exit cleanly instead. All three
    failure paths plus the no-database-present path were tested before the
    dress rehearsal against a real copy of the dev machine's own database,
    run exactly as the developer will run it, end to end, `.bat` included.
    **Verified independently that the kit's snapshot of migration 011 is
    byte-identical to the committed file** â hashed both copies myself
    (`md5sum`), not taken from the report: `5a5142a9â¦` on both sides â so
    the kit proves the file that actually shipped, not a stale copy taken
    before the last edit.
- Tests: `tst_CertificateListNumber.cpp` extended with 22 accept rows
  (one real code from every annex, a lowercase prefix, the 6-letter
  boundary, a prefix without its dot) and 17 reject rows, plus six new
  sort functions proving the full worked example from the spec, the
  unknown-prefix fallback, and the unknown-vs-unknown tiebreak.
  `tst_CertificateRepositoryValidation.cpp` gained the same accept/reject
  coverage at the repository level plus two tests writing straight past
  `validateCertificate()` with a raw `INSERT` â one proving the widened
  `CHECK` accepts every real annex code, one proving it still refuses what
  `GLOB` can actually catch â the same role the existing no-expiry
  `CHECK`'s own test already plays. `tst_CertificateCsvFormat.cpp`'s
  invalid-`No.` example was replaced (its old example, a letter before the
  first digit, is now simply a one-letter prefix and is valid) and
  prefixed codes added to the valid set.
- **One existing assertion had to flip from reject to accept, in three
  files, and there's no way around it.** A letter before the first digit
  (the headline invalid case in the original rule) is now structurally
  identical to a one-letter prefix like `S1` â there is no pattern that
  accepts `S1` and refuses it. Moved to the accepted side in
  `tst_CertificateListNumber.cpp`, `tst_CertificateRepositoryValidation.cpp`,
  and `tst_CertificateCsvFormat.cpp`, each with a comment explaining why,
  rather than carving out an exception to avoid the flip.
- **A real mistake in my own spec, caught during implementation, not
  before it shipped.** Â§5 originally named `"6P"` as a case to keep
  refusing. Wrong: `6P` is plain "digits, then letters" â the ordinary
  `15D` shape â and has always been valid. The invariant that actually
  needs a test is a digit reappearing *after* letters (`3A1`, `1A2B`,
  which would make the split ambiguous), which is what the spec and the
  test suite both assert now. Corrected directly in the spec, not through
  Claude Code, since it's a documentation fix rather than a code change â
  and it took two attempts: the first edit reported success but never
  actually landed on disk, caught only because Claude Code read the file
  fresh before committing it and found the old text still there.
- Full clean Debug + Release rebuild from nothing (both trees deleted and
  confirmed absent first, per `CLAUDE.md` Â§10.1) and `ctest`, **43/43
  passing in both**, zero configure/build warnings in either.
- Committed as **`8f16dfb`** (10 files: `CMakeLists.txt`, the new
  migration, `Certificate.h/.cpp`, `CertificateValidation.cpp`, the three
  test files, the new spec, and the `certificate-crud-spec.md` pointer;
  +744/â36) â kept separate from **`d9aae0b`**, which is the previous
  round's (usability fixes) `PROJECT-STATUS.md` write-up rather than this
  one, committed first so it doesn't read as buried inside this round's
  feature commit. Both staged-file lists were read back before committing
  â 1 file, then exactly the intended 10 â confirming nothing from
  `Claude outputs/` or `dist/` was swept in either time. **Not pushed**;
  `main` is two commits ahead of the remote, pending the developer's
  go-ahead once the work-laptop proof comes back green.

Production files stayed small: `Certificate.h` 106 lines, `Certificate.cpp`
196, `CertificateValidation.cpp` 68, migration 011 itself 136. No new entry
for the size-debt list below. `CertificateListWidget.cpp` is untouched by
this round and remains the project's single most over-guideline file at
554 lines â still worth its own small round, not bolted onto a feature,
whenever that's next.

---

### Vessel Archive / Restore â

The "small follow-up" `vessel-crud-spec.md` Â§2 deferred back at step 4 â
removing a vessel from the fleet â built now that the certificates module
exists and there is something real to design it against. Spec:
`docs/vessel-archive-spec.md`.

Archive, never delete: `CLAUDE.md` Â§6 rule 4 bans `DELETE FROM`, so the
only available action is flipping `is_deleted`, and "Archive" is the
honest label for it. Restore was built in the same round rather than
deferred â once `list()` stops returning a vessel, an app with no restore
path would need its database hand-edited to undo a misclick.

**No cascade, and it is now proved rather than argued.** `archive()`
touches exactly one row. Every path to a vessel's certificates goes
through `VesselRepository::list()` or `findById()`, both of which already
excluded archived rows, so the certificates, endorsements, extensions and
attachments go quiet and come back untouched on their own.
`archivingAVesselHidesItsCertificatesFromTheAlertSweep()` in
`tst_Alerts.cpp` drives `CertificateAlertProvider::attentionByVessel()`
directly: two vessels with outstanding certificates, archive one, the
sweep drops to one row, the certificate's own `is_deleted` is asserted
still `0`, and a restore brings the row back with no second write.

Implementation:

- **`core/Vessel.h`** gains `bool isArchived`, backed by the existing
  `is_deleted` column rather than a new one.
- **`core/VesselRepository`** â `is_deleted` appended to `kSelectColumns`
  and read as `value(8)` in `vesselFromRow()`. Appended, never inserted:
  both are positional, and a column added mid-list would shift every field
  after it so that each silently starts reading the column to its right,
  which looks like nothing at all at a glance. `list()`/`findById()` take
  a trailing `includeArchived = false`, so every pre-existing caller keeps
  its exact behaviour with no edit of its own. `list()`'s `WHERE` is now
  assembled from whichever filters apply rather than from a `1 = 1`
  placeholder.
- **`archive()` / `restore()`** refuse outright for `isScopedToOneVessel()`
  â the bare form `create()` uses, deliberately *not* `update()`'s looser
  "scoped and not my own id". A VESSEL installation may not archive even
  its own ship; this is fleet management.
- Both **pre-read the row** (`findById(..., includeArchived = true)`)
  instead of inferring failure from `numRowsAffected()`. `update()` can
  collapse its zero-row case into one message because it has only one
  cause; these have two â an id that isn't there, and a vessel already in
  the state being asked for â and one message would be wrong half the
  time. Four distinct messages result, each pinned by a test.
- **`VesselListWidget`** â "Show archived vessels" checkbox (off by
  default), one context-sensitive `&Archiveâ¦` / `&Restore` button
  disabled when nothing is selected, a confirmation on Archive only, and
  `emit vesselsChanged()` on both.

Judgment calls where the spec left the choice open, and one where it
offered an option that does not work:

- **Archived rows are greyed and italic, not `setEnabled(false)`.** The
  spec offered disabling the row's items as one of two acceptable
  mechanisms. It is not usable: a disabled `QTableWidgetItem` cannot be
  selected, and an archived row that cannot be selected is one whose
  Restore button can never be reached. Greyed via the palette's disabled
  text colour plus italic, which leaves the row selectable.
- **The Status column appears only while the toggle is on.** A column
  reading "Active" on every row in the default view is noise, so
  `setColumnHidden()` ties it to the checkbox: the normal fleet list looks
  exactly as it did, and ticking the box adds an unambiguous word rather
  than relying on colour alone.
- **No ellipsis on `&Restore`.** An ellipsis promises a further question;
  Restore deliberately asks none.
- `editVessel()` checks `isArchived` off the row's own item data **before**
  calling `findById()`, and says "This vessel is archived. Restore it to
  make changes." Letting it fall through would hit `findById()`'s default
  exclusion and produce "This vessel is no longer in the database" about a
  vessel sitting visible on screen.

**A prediction in the spec turned out to be wrong, and the test now says
so.** Â§6 states that archiving frees a vessel's IMO number for reuse, so
that a later restore could fail the uniqueness check. It cannot.
`migrations/002` declares `imo_number TEXT NOT NULL UNIQUE` â a plain
table constraint with no `is_deleted` condition â so an archived vessel
keeps its number and nothing can take it meanwhile. The right answer in
domain terms too: an IMO number belongs to a hull for life and is never
reassigned. `anArchivedVesselStillHoldsItsImoNumber()` pins the real
behaviour. `restore()`'s IMO check is kept as an unreachable backstop,
commented as such, because it costs one query and becomes load-bearing
the day that `UNIQUE` is ever relaxed to a partial index.

The one live consequence: because `isImoNumberTaken()` filters to
`is_deleted = 0` while the constraint does not, trying to add a *new*
vessel reusing an archived one's IMO number now fails with the raw
`UNIQUE constraint failed: vessel.imo_number` rather than the friendly
"This IMO number already belongs to another vessel." Before this round
the two could not disagree, because nothing could set `is_deleted`. Noted
under outstanding debt; the one-line fix is dropping the `is_deleted`
filter from `isImoNumberTaken()` so the check agrees with the database,
and it is the developer's call because it changes a documented rule.

Tests â 43/43 suites pass, Debug and Release, 0 compiler warnings:

- `tst_VesselRepositoryScope.cpp` (10 passes): archive and restore refused
  in VESSEL mode, including the installation's own vessel, with the row
  verified still active afterwards.
- `tst_VesselRepositoryWrites.cpp` (18): the flag set, revision bumped,
  creation columns untouched, row still present; all four failure messages
  distinct; restore round-trip with revision reaching 3; the IMO finding
  above; and the default-versus-opt-in behaviour of both reads.
- `tst_VesselSelectorRefresh.cpp` (9): archiving the vessel currently on
  screen leaves `CertificateListWidget::vesselId()` empty via the existing
  `refreshVesselSelector()` path, and a second test drives the real button
  â select row, press Archive, answer the modal Yes â to cover the wiring
  rather than just the repository.
- `tst_Alerts.cpp` (16): the no-cascade proof described above.

The `emit vesselsChanged()` on archive was vacuity-checked: commenting it
out makes `archivingAVesselRemovesItFromTheSelector()` fail, and the file
was restored byte-identically afterwards. That signal is the only thing
keeping the certificates toolbar in step with the fleet
(`certificate-crud-spec.md` Â§8.1 is the defect report from the last time
something changed the fleet without it).

Sizes: `VesselRepository.cpp` is now **522 lines** and
`VesselListWidget.cpp` **319**, both over `CLAUDE.md` Â§9's ~300. See the
debt list below.

---

### Vessel archive follow-up â IMO message, and two files over the guideline â

The two loose ends the first round left, written up as
`vessel-archive-spec.md` Â§10 and built together.

**Â§10.1 â the IMO check now agrees with the database.** The first round
surfaced a real divergence: `isImoNumberTaken()` filtered to
`is_deleted = 0`, while migration 002's `imo_number TEXT NOT NULL UNIQUE`
has no such condition. Before archiving existed the two could never
disagree. Afterwards they could, and the result was that adding a vessel
reusing an archived one's number passed the application's check and was
then refused by SQLite as raw `UNIQUE constraint failed: vessel.imo_number`.

The check stops filtering on `is_deleted`, so it sees exactly what the
constraint sees. It is also no longer a bare yes/no:
`findImoNumberHolder()` returns who holds the number and whether they are
archived, because the message depends on it:

- Active holder â unchanged wording. Naming a vessel the user can already
  see in the list tells them nothing.
- Archived holder, from `create()` â *"This IMO number belongs to the
  archived vessel 'X'. Tick "Show archived vessels" and restore it instead
  of adding it again."* An archived vessel is invisible by default, so a
  generic message would send someone hunting for a ship that is not in the
  list.
- Archived holder, from `update()` â the same sentence without the restore
  hint. Someone correcting a vessel's details is not trying to add one, so
  Restore is not the answer to their problem.

That is also the right answer in domain terms, which is what settled it:
an IMO number belongs to a hull for life and is never reissued, so the
database was right and the application was wrong.

`restore()`'s own IMO check stays as a backstop and now cannot fire for
two reasons rather than one â the `UNIQUE` constraint, and the fact that
the only row the check could match is the vessel being restored, which
`excludeId` removes. Kept because it costs one query and becomes
load-bearing the day that constraint is relaxed to a partial index.

**Â§10.2 â file sizes.**

`VesselListWidget.cpp` **319 â 220 lines**, under the guideline.
`VesselArchiveActions` is split out along the same seam
`CertificateDeleteActions` was, and owns the button, its label and
enabled state, the confirmation, and both actions. The widget keeps the
table, the reload and the edit dialog.

The id and archived-flag item roles are now declared once in
`VesselArchiveActions.h`, since the widget writes them and the actions
class reads them, and a disagreement would have been silent. The widget's
`Column::Name` is *defined from* the shared column constant rather than
repeating `0`, so the column carrying the roles cannot drift from the
column the screen puts them on.

`VesselRepository.cpp` **522 â 557 lines â still over, and it went up.**
Reported rather than fixed by splitting the class across files, as Â§10.2
asked. `archive()` and `restore()` do now share
`checkArchiveChangeAllowed()` (empty-id guard, OFFICE-only refusal,
pre-read, already-in-that-state check) and `writeArchivedFlag()` (the
`UPDATE`, the `numRowsAffected()` backstop), with every message derived
from the direction rather than passed in, so the two cannot drift apart
in wording. `archive()` is down to ten lines. But Â§10.1 landed in the
same file in the same round and added more than the deduplication
removed â `findImoNumberHolder()` is larger than the `isImoNumberTaken()`
it replaced, and `imoNumberConflictMessage()` is new. Of the 557 lines,
**394 are code**; 87 are comments and 76 blank.

Getting this file under ~300 needs extracting a real collaborator rather
than more deduplication â the IMO-conflict logic is the obvious
candidate, at roughly 75 lines and genuinely separable â and that is a
decision worth making deliberately rather than at the end of a feature
round. Carried in the debt list.

**Verification.** Clean Debug and Release rebuilds, 0 warnings, 43/43
suites. `tst_VesselRepositoryWrites` is at 19 passes: the reworked
`anArchivedVesselStillHoldsItsImoNumber()` now asserts the error names
the archived vessel, suggests restoring it, and does **not** contain
`UNIQUE constraint`; the new `updateRejectsAnArchivedVesselsImoNumber()`
asserts the same minus the restore hint. The pre-existing duplicate-IMO
tests for active vessels pass unchanged, which is what confirms Â§10.1
changed only the archived case.

The `emit vesselsChanged()` vacuity check was repeated after the
extraction, because moving code is exactly how that signal gets lost:
removing it makes `archivingAVesselRemovesItFromTheSelector()` fail, and
the file was restored to the same md5 afterwards. The button also kept
its position in the layout â the test that finds it by index passed
without being touched.

---

### Annual surveys â the latest survey counts â

`docs/survey-latest-counts-spec.md`. Not a feature: a correction to how
the annual track is read, found on a real certificate.

**The bug, on V TRE's Load Line certificate.** Issued 29 May 2022,
expires 09 Mar 2027, so its anniversaries are 09 Mar 2024, 2025 and 2026.
One annual endorsement recorded â 12 Apr 2026, Iskenderun. The list
showed it **Overdue, â519 days**, against a window that had closed on
09 Jun 2025.

`SurveySchedule::evaluateAnnual()` walked the anniversaries in order and
gave each one the earliest endorsement dated on or after its own window
opened. The 2026 survey was therefore claimed by the **2024**
anniversary, counted as a late survey for it, and 2025 was left with
nothing to satisfy it. The warning only cleared once the developer had
entered every past annual date.

That is the wrong question to ask of this office's data. The company's
S-14 report records the **last** annual survey, not the full history, and
that is what gets entered.

**The rule now.** The latest annual survey covers its own anniversary and
every anniversary before it; only anniversaries after it remain. Which is
what `certificate-control-spec.md` Â§3.3 always said â *"the system always
looks forward from the latest endorsement of the matching survey type"* â
and what the claim-walk added to Â§4.5 for late surveys had drifted away
from. This round puts the code back on Â§3.3.

Concretely: find the last anniversary whose window had opened by the day
the latest survey was done, treat it and everything before it as
satisfied, and start tracking at the one after. A survey dated before even
the first window opens still covers nothing, unchanged. A survey done
after its own window closed still counts, and is still recorded as late in
`reason` â but only for the anniversary it actually covers, so there is at
most one late note instead of one per anniversary.

**The accepted trade-off, recorded deliberately.** Once a later annual
survey is recorded, a genuinely missed earlier one is no longer flagged.
The developer chose this knowingly: in practice a missed annual is dealt
with by the flag or class at the time, and the office tracks forward from
the last survey. `aMissedEarlierAnnualIsNotReportedOnceALaterOneExists()`
pins it, with a comment saying so, so nobody "fixes" it later.

**What did not change.** The `endorsement` table, its data, the
Endorsements list and the endorsement UI â the full history is still
recorded and still shown, only the evaluation changed. No migration, no
schema change. The intermediate track is untouched (one survey per term,
already counting anything on or after its window opens), as are
extensions, renewal dating and expiry severity. `REPLACES_ANNUAL` still
contributes its intermediate candidates exactly as before.

This also settles the "endorsement model rework" question deferred since
step 13 â whether to keep only the most recent survey per track. The
answer is: keep the full history, schedule from the latest.

**Verification.** Clean Debug and Release rebuilds, 0 warnings, 43/43
suites. `tst_CertificateStateSurvey` is at 18 passes, three of them new:
the V TRE case with its real dates, the single late note naming only the
anniversary it covers, and the trade-off test above.
`eachAnniversaryClaimsTheEarliestEndorsementAvailableToIt` kept passing
but its name described the rule that had just been removed, so it is now
`theLatestSurveyCoversEveryAnniversaryBeforeIt`.
`anEndorsementBeforeTheFirstWindowOpensSatisfiesNothing` passes unchanged.

The three new tests were run against the old algorithm before the change
was kept, and all three failed â the V TRE one with the Â§1 bug reproduced
word for word: *"Survey overdue: the window for 09 Mar 2025 closed on
09 Jun 2025. The 09 Mar 2024 survey was completed late, on 12 Apr 2026."*

**One existing assertion had to change**, in
`tst_CertificateCsvImportSurveys`. The old
`asingleMostRecentDateWouldHaveReportedTheSameShipOverdue()` existed to
justify the multi-date `Annual Surveys` CSV column: it showed that
importing only the most recent date produced `Overdue`, because the
claim-walk gave that one date to the oldest anniversary. Under the new
rule the two readings agree â one date and the full history both say
`NotDue` â so the assertion was asserting the bug. Rewritten as
`aSingleMostRecentDateNowAgreesWithTheFullHistory()`, which asserts that
agreement and records why the column stays regardless: the history is
itself the record, shown in the Endorsements list, the PDF statement and
the audit trail, and an import that kept only the last date would lose it
for good. Nothing else in the suite needed touching â including
`tst_CertificateListStatus`, `tst_CertificateRenewal` and `tst_Alerts`,
which the spec flagged as possible casualties.

**File sizes.** `SurveySchedule.cpp` 178 â 200 lines, well under the
guideline; the new algorithm is shorter than the walk it replaced, and
the growth is the comment explaining why it changed.
`tst_CertificateStateSurvey.cpp` is 316 â **426 lines** and
`tst_CertificateCsvImportSurveys.cpp` 417 â **429**, both over ~300 and
both already over before this round. Reported, not split: the obvious
seam is to move the five matching-order cases into a
`tst_CertificateStateSurveyMatching` of their own, which is a
housekeeping decision rather than part of this fix. Carried in the debt
list.

---
---

### Housekeeping â file sizes, the chooser's last folder, two small fixes â

`docs/housekeeping-round-spec.md`. Round 2 of closing out Certificate
Control. No behaviour change anywhere except Â§5, and every existing test
passes as it stands â the only test edits are moves.

**Â§2 â `VesselRepository.cpp` 557 â 430 lines.** Two helpers, both in
`core/`, both used only by this repository, which is what `CLAUDE.md` Â§9
allows for a helper holding SQL.

`VesselImoNumberCheck` (57 + 79) took `findImoNumberHolder()`,
`imoNumberConflictMessage()` and the holder type â the ~75-line piece the
last round named as the obvious candidate. `create()`, `update()` and
`restore()` call it; every message is word for word what it was.

`VesselArchiveWriter` (45 + 132) took the archive pair. Â§2.2 made this
conditional on the file still being well over ~300 after the first move;
it was, at about 495, so it was done. The one judgment inside it: the
pre-read used to go through `VesselRepository::findById()`, which reads
the whole positional column list. The helper reads `imo_number,
is_deleted` instead, so the one place that column list lives stays the
one file whose queries use it. That read has no vessel-scope clause and
none is missing â the OFFICE-only refusal above it means an OFFICE
installation is the only one that ever reaches it, and its scope filter
is empty. Its SQL-failure message is the same string `findById()` used,
so even that unreachable path reads identically.

**Still 430, and that is where it stops.** 307 of those lines are code.
What remains is `list`, `findById`, `validate`, `create`, `update`,
`setAttachmentRootPath`, `archive`, `restore` and the row mapping, which
is the class. The one other separable piece is the anonymous namespace at
the top (`kSelectColumns`, `vesselFromRow()`, the null-handling helpers),
and moving it would be actively worse: that file's own warning comment is
about keeping the column list and the queries that read it positionally
in step, and a file boundary between them is exactly what the comment
warns against. Â§1 says report the number and stop rather than invent a
seam, so that is what this is.

**Â§3 â `CertificateListWidget.cpp` 554 â 379 lines.** Two splits, not one.

`CertificateRowRenderer` (76 + 127, `ui/`) took `fillRow()`, the
attachment glyph, `expiryLabel()` and the `static_assert` tying the row
data to its column â the same seam `CertificateListActions`,
`CertificateIoActions` and `CertificateDeleteActions` were cut along. The
`Column` enum and the column count moved into its header, because the
renderer writes the cells while the widget labels, sizes and sorts them,
and a disagreement about which column is which would be silent. The
widget aliases it back to `Column` locally, so not a line of the
remaining code had to change.

That left 441, still well over, so Â§3.2's "choose the next split
yourself" applied. **I did not take the constructor's layout code**,
which Â§3.2 suggested. A class whose job is to call `addWidget()` twelve
times would need the table, seven buttons and a checkbox handed to it â
ten parameters for no decision of its own, which is Â§1's "helper with no
real boundary is worse than a long file".

What I took instead was the first half of `reload()`, into
`CertificateListRows` (71 + 102) â and into `service/`, a layer down,
rather than another `ui/` helper. That code reads the alert thresholds,
turns a core `AppSetting` into this module's `AlertThresholds`, looks up
every certificate's endorsements and active extension, runs
`computeCertificateState()` and drops the rows the "needs attention"
filter excludes. Every one of those is a decision about what a value
should be, which `CLAUDE.md` Â§4 rule 3 says a widget may not make: a
widget may format and display a value, not decide it. So the remaining
oversize was partly code that had been in the wrong layer since step 7,
and Â§9's own instruction is to split along layer boundaries first. The
widget now reads today's date â still the one legitimate place in the
chain â asks the service for the vessel's rows, and draws them. It also
no longer holds an `AppSettingRepository` reference at all.

`CertificateAlertProvider` does the same gathering for the sidebar badge,
over the fleet instead of one vessel, and both files already carry
comments saying the two must agree. Making them share this class is the
obvious next move and is deliberately **not** attempted here: the loops
differ in shape and in warning text, and changing what the badge counts
does not belong in a housekeeping round. That is written into the new
class's header so it is not lost.

**Still 379** (244 code). Stopping there, per Â§6. The remaining bulk is
one 125-line constructor, and the argument against splitting it is the
one above.

The three list suites â `tst_CertificateListWidget`,
`tst_CertificateListStatus`, `tst_CertificateListColumns` â pass
untouched, which is Â§3's stated proof that the screen looks exactly as it
did.

**Â§4 â the survey suites.** `tst_CertificateStateSurvey.cpp` 426 â 285,
with the five matching cases in a new
`tst_CertificateStateSurveyMatching.cpp` (165). **16 test functions
before, 11 + 5 = 16 after** â the two suites report 13 and 7 passes, each
counting its own `initTestCase` and `cleanupTestCase`. The project now
has 45 suites.

`tst_CertificateCsvImportSurveys.cpp` (430) was **left alone**, per Â§4's
"split only if a clean seam exists". There is none: all nine cases run on
one 66-line fixture â a `QTemporaryDir`, a database connection,
`importOneRow()` and `endorsementCountFor()` â so any cut either copies
that fixture into a second file or needs a new shared support header, and
the cases all answer the one question of what the two survey-list columns
do. 300 of its 430 lines are code.

**Â§5 â the attachment chooser remembers the last folder.** The one
visible change in the round. After a successful pick it stores a folder
in `QSettings` under `ui/attachmentChooser/lastFolder`: for a file the
folder holding it, for a folder of documents that folder's *parent*, so
the folder just chosen is visible among its neighbours next time rather
than shown from the inside. One remembered folder, shared by both
dialogs. `QSettings` and not `app_setting`, for the reason
`TableHeaderSettings` already gives â which folder this machine's
documents sit in means nothing on the other side of a sync.

It falls back to Documents when the remembered folder no longer exists
(renamed, deleted, a stick pulled out â Qt would otherwise drop to
whatever directory the application was started from), and when it is the
vessel's own attachment folder or inside it. That second case keeps the
safety reason the old comment gave: the managed folder is the one place a
source must never be picked from, because copying a file onto itself only
ever goes wrong. It can arise in ordinary use â the moment a vessel is
pointed at a folder documents were once picked from.

The "inside" test compares cleaned absolute paths and requires a whole
path segment, so `fleet/ships-scans` does not count as inside
`fleet/ships`. It compares **case-insensitively on every platform**,
which is the stricter reading rather than the accurate one. On Windows it
is simply correct; on Linux it can call a folder "inside" when it is not,
and the cost of that is opening at Documents, no worse than a first run.
The mistake the other way round would open the dialog inside the managed
folder.

Plumbing: the chooser is a widget-layer helper with no repositories, so
the vessel's folder is passed in.
`VesselAttachmentRoots::configuredRoot()` and
`CertificateAttachmentService::vesselAttachmentRoot()` are the new
accessors; `CertificateAttachmentActions` and `AttachmentSourceField`
supply it. The field takes it as a **required** constructor argument,
not a defaulted one, so a future dialog cannot forget it â
`CertificateEditDialog` and `CertificateExtensionDialog` were both
updated, and the edit dialog now keeps the vessel id it was already
being given.

`tst_AttachmentChooserFolder` (172, nine cases) tests the decision as a
function: nothing remembered â Documents; remembered and still there â
it; deleted â Documents; the vessel's folder, and a folder inside it â
Documents; a similarly named neighbour â still allowed; a file remembers
its folder; a folder remembers its parent; and an empty path remembers
nothing, which is the guard that makes Cancel harmless. It writes to a
throwaway `.ini` per test through a new
`AttachmentChooser::setSettingsFileOverride()`, the same override
`TableHeaderSettings` has and for the same reason (`CLAUDE.md` Â§10.1).
The modal dialog itself is not driven, which Â§5 says it needn't be.

Vacuity-checked: disabling the managed-folder guard makes exactly the two
tests that assert it fail, and the file came back to the same md5.

**Â§6 â the two small fixes.** `TransactionScope::commit()` now clears its
"open" flag only after `QSqlDatabase::commit()` has actually succeeded.
Before, a failed commit left the transaction open on the connection with
the destructor no longer willing to roll it back, so the next statement
on that connection would have run inside it. Never seen in practice â the
one caller treats a failed commit as a failed import and stops â but the
destructor is the entire point of the class. And `MainWindow.cpp` now
includes `<QSignalBlocker>` directly instead of relying on a transitive
include.

**Â§7's dropped item** is recorded as dropped: the first-run wizard cannot
hit a duplicate IMO number, because it only runs when there is no
installation row and vessel rows only exist after one has been set up.
Struck from the debt list rather than carried.

**Every file touched, before and after.** Over the ~300 guideline in bold.

| File | Before | After |
|---|---|---|
| `core/VesselRepository.cpp` | 557 | **430** |
| `core/VesselRepository.h` | 125 | 96 |
| `core/VesselImoNumberCheck.h` / `.cpp` | new | 57 / 79 |
| `core/VesselArchiveWriter.h` / `.cpp` | new | 45 / 132 |
| `certificates/ui/CertificateListWidget.cpp` | 554 | **379** |
| `certificates/ui/CertificateListWidget.h` | 121 | 129 |
| `certificates/ui/CertificateRowRenderer.h` / `.cpp` | new | 76 / 127 |
| `certificates/service/CertificateListRows.h` / `.cpp` | new | 71 / 102 |
| `certificates/ui/AttachmentChooser.h` / `.cpp` | 20 / 34 | 49 / 158 |
| `certificates/ui/AttachmentSourceField.h` / `.cpp` | 46 / 74 | 52 / 78 |
| `certificates/ui/CertificateAttachmentActions.cpp` | 216 | 220 |
| `certificates/ui/CertificateEditDialog.h` / `.cpp` | 85 / 218 | 89 / 220 |
| `certificates/ui/CertificateExtensionDialog.cpp` | 130 | 132 |
| `certificates/service/CertificateAttachmentService.h` / `.cpp` | 157 / 224 | 163 / 229 |
| `core/VesselAttachmentRoots.h` / `.cpp` | 95 / 330 | 103 / **342** |
| `core/TransactionScope.h` | 58 | 70 |
| `app/MainWindow.cpp` | 322 | **323** |
| `tests/â¦/tst_CertificateStateSurvey.cpp` | 426 | 285 |
| `tests/â¦/tst_CertificateStateSurveyMatching.cpp` | new | 165 |
| `tests/â¦/tst_AttachmentChooserFolder.cpp` | new | 172 |
| `CMakeLists.txt` | 238 | 243 |
| `tests/CMakeLists.txt` | 133 | 138 |

Two of those were already over the guideline before this round and grew
by the smallest amount that would do the job: `VesselAttachmentRoots.cpp`
330 â 342 for `configuredRoot()`, and `MainWindow.cpp` 322 â 323 for the
one include. Neither was split â the brief named specific files, and
widening it to a file that needed one line would have been scope creep.
They stay on the debt list.

**Verification.** Clean Debug and Release rebuilds, 0 warnings, **45/45
suites** in each.

---

### Step 15 â Database backup & restore â

`docs/database-backup-spec.md`. The last feature of Certificate Control:
the database only, with manual Back up / Restore in Settings and an
automatic daily backup to a folder of the developer's choosing.

**The rule everything here follows (Â§1).** The program never guesses where
its database is. `CLAUDE.md` Â§10.1 exists because a "back up, delete,
restore" run from outside the app used the plain `%APPDATA%` path while
the running app was on a virtualized copy, and a real database was lost.
So: backing up reads through the program's **own open connection**;
restoring swaps files in the folder `Database::defaultFilePath()` returns â
the same call `main()` opens the database with, so it is the right folder
by construction; and **nothing is ever deleted** by a restore.

**Â§2 â making a backup.** SQLite's `VACUUM INTO`, which writes a complete,
consistent copy while the program keeps running. No copying of a live
file, no second path to get wrong.

Two details carry real weight. It writes `<name>.db.tmp` and renames only
once the file is whole, so a Google Drive or OneDrive client never sees a
half-written file â and `VACUUM INTO` refuses an existing target anyway,
which the temporary name sidesteps. Then it opens the new file on a
separate **read-only** connection and runs `PRAGMA integrity_check`; a
backup that fails is deleted (it is still our own `.tmp`) and reported as
a failure, never left under a name that looks good.

Names are `ship-management-<node>-<date_time>.db` for manual and
`ship-management-auto-<node>-<date>.db` for automatic, so one Google
Drive folder can hold two computers' backups without a clash.

**Â§3 â the Settings section.** `DatabaseBackupSettings`, its own widget
the way `AttachmentFolderSettings` is. Back up nowâ¦, Restore from
backupâ¦, a "Back up automatically once a day" checkbox, the folder with a
Chooseâ¦ button, and a "Last automatic backup" line. Choosing a folder
ticks the checkbox, because choosing one is how somebody says they want
this on.

**The folder and the on/off flag live in `QSettings`, not the database.**
A backup folder is a path on *this* computer; stored in `app_setting` it
would travel inside a backup and arrive on another machine pointing at a
folder that does not exist there. Same reasoning as `TableHeaderSettings`
and the attachment chooser's last folder. The "Last automatic backup"
line is read from the folder's own files rather than from a stored date,
so a folder that was emptied or swapped tells the truth about itself.

**Â§4 â the daily backup.** Runs in `main()` after migrations (so the copy
carries the current schema) and after the installation is resolved (so it
is filed under this node's name). It is due only when there is no
automatic backup for this node dated today *in that folder* â decided
from the files, not from a stored date, for the same reason as above.

It keeps the ten newest and deletes older ones, and this is the one part
of the whole feature that deletes anything, so what it must **not** touch
is tested as carefully as what it does: only files matching its own
automatic pattern for its own node id. Never a manual backup, never
another computer's, never anything else in the folder.

**It can never stop the program starting.** A missing folder â Google
Drive not running, a USB drive unplugged â and every other failure come
back as values, get logged, and show as a line in the status bar beside
the node id. `runIfDue()` reads no settings of its own either; whether the
daily backup is switched on at all is `main()`'s question, which keeps the
core function testable with nothing but a folder and a date.

**Â§5 â restoring.** Three stages, and the live database is not touched
until the last of them.

*Checking (Â§5.1).* On a read-only connection of its own:
`integrity_check`; then this program's four tables and exactly one
`installation` row; then that its schema is **not newer** than this
program â compared against `MigrationRunner::highestAvailableVersion()`,
which is new. An older backup is accepted, because the ordinary
migrations bring it up to date on the next start. A newer one is refused:
this program has no idea what a migration it does not carry did to the
data.

*Confirming (Â§5.2).* `RestoreConfirmationDialog` â its own class, because
the side-by-side table needs a real layout and because another hundred
lines inside the settings widget would have taken it over the guideline.
Mode, vessels, certificates and last change in two columns, with a bold
line above when the backup is from a different installation ("This backup
is from the vessel V UNO; this computer will become that vessel's
installation"). **No is the default button**, so Enter or a stray
double-click cannot replace a working database. Both columns come from
the same `summarise()` call shape, so the two sides cannot disagree about
how they were counted.

*Doing it (Â§5.3).* Not during the session â repositories and screens all
hold the open connection. The checked backup is copied in beside the live
database as `ship-management.restore-pending.db` (temporary name, then
renamed), and the program restarts itself. At the next start, **before
anything opens the database**, `RestoreSwap::applyPending()` renames the
live database to `ship-management.before-restore-<timestamp>.db` and the
pending file into its place.

Two things there are worth knowing. The old database's `-journal`, `-wal`
and `-shm` travel with it: a `-wal` left beside the *restored* database
would be applied to a different database, which is how a good file gets
ruined. And if the second rename fails, the safety copy is put back, side
files first â the folder is never left without a database. If the restart
cannot be launched, the pending file is still in place and the message
says to start the program again; nothing is lost.

**Â§6 â where the code lives.** Five new classes in `core/`
(`BackupSettings`, `DatabaseBackup`, `BackupFileInspector`,
`AutomaticBackup`, `RestoreSwap`), none with a widget in it; two in
`app/`. **Every function that touches files takes the folder as a
parameter**, and only `main()` passes the real one, through a new
`dataFolder()` helper built from `Database::defaultFilePath()`. That is
what lets all four new test suites run inside a `QTemporaryDir`.

`RestoreSwap::liveFileName()` derives the database's name from
`Database::defaultFilePath()` rather than repeating the literal: two
strings that have to match are two strings that eventually will not.
`MigrationRunner::compiledInPath()` is new for the same reason â `main()`
and the backup check both needed `":/migrations"`, and it was spelled out
in `main.cpp` before.

**Tests â 4 new suites, 45 cases, and the project is at 49 suites.** All
on temporary folders and a throwaway settings file; nothing touches the
real data folder or the real settings (Â§7, `CLAUDE.md` Â§10.1).

- `tst_DatabaseBackup` (9): the backup has the same rows as the original
  and the schema with it; no `.tmp` survives; a missing folder is reported
  and **not created**; an existing file is replaced only after the new one
  is complete; a leftover `.tmp` does not poison the next attempt; and the
  naming rules, including every name pruning must refuse â a manual
  backup, another node's, an unrelated file, a `.tmp`, and a node id that
  merely *begins* with this one.
- `tst_BackupFileInspector` (12): accepts a complete backup, reports its
  numbers, names a vessel installation; refuses a file that is not a
  database, a missing file, a sound database that is somebody else's, one
  with no installation row, one with two, and one with a newer schema;
  accepts an older schema.
- `tst_RestoreSwap` (11): staging, the swap, the safety copy with the old
  contents intact, the side files travelling with it, a fresh install with
  no database yet, and a failed second rename putting the original back.
- `tst_AutomaticBackup` (13): due and not due, due again when only another
  node's backup is there, due again when the folder was emptied, a missing
  folder and no folder reported without being fatal, the write and the
  "not twice in a day" loop, pruning keeping the ten newest, and pruning
  leaving everything else alone.

**Vacuity check, and a correction to my own first attempt.** Pruning
deletes files, so I checked that the tests guarding it actually bite. The
first probe â removing the `startsWith()` guard in
`dateOfAutomaticFileName()` â left all 13 passing, and the reason is not
a weak test: the offset arithmetic that follows computes the date's
position *from* the expected prefix, so a wrong node still parsed to an
invalid date and was rejected anyway. The probe had changed nothing. A
second probe that genuinely removed node isolation (match any
`ship-management-*.db`, parse the last ten characters as the date) failed
three tests, `pruningLeavesEverythingElseAlone` among them. The file came
back to the same md5 both times.

**What the developer checks by hand (Â§7).** The restart itself and the
dialogs. Everything behind them is covered above.

**File sizes.** Every new file is well under the guideline â largest are
`BackupFileInspector.cpp` 276 and `DatabaseBackupSettings.cpp` 272.
`app/MainWindow.cpp` went **322 â 340**, already over before this round
and up by the eighteen lines of `showStartupNotice()` and two constructor
parameters; not split, for the same reason as last round. `main.cpp` 162 â
244, `SettingsPage.cpp` 190 â 204, `MigrationRunner.cpp` 271 â 296 â all
under.

**Existing tests that had to change, and why.** `SettingsPage` and
`MainWindow` now take the open connection and the data folder, because the
Settings page carries a section that needs both. That is a new dependency
on a screen, so its tests construct it with that dependency: 7 sites in
`tst_SettingsPage` and 15 `MainWindow` sites across `tst_Alerts`,
`tst_ModuleRegistry` and `tst_VesselSelectorRefresh`. Each of those four
suites also gained a `QTemporaryDir` for the folder and a
`BackupSettings::setSettingsFileOverride()` in `init`/`cleanup`, so that
building the backup section in a test cannot read or write the
developer's own settings. No assertion changed in any of them.

A defaulted, nullable connection would have avoided the churn, and was
rejected: a widget with a "built without backup support" mode that exists
only for tests is worse than four mechanical edits.

**Verification.** Clean Debug and Release rebuilds, 0 warnings, **49/49
suites** in each.

---

### Step 15 follow-ups â a cancelled restore, and restoring from first run â

`docs/database-backup-spec.md` Â§10, the two things reviewing `d702988`
turned up. Also `docs/machine-setup.md`, rewritten around Back up â
Restore instead of finding `ship-management.db` by hand, which Â§9 said
would happen once this shipped.

**Â§10.1 â a side file that will not move now cancels the restore.**

`applyPending()` used to *delete* a `-journal`, `-wal` or `-shm` it could
not rename into the safety copy, and carry on. The comment justifying that
said its contents were already in the safety copy because the database had
been closed cleanly â and that was wrong about when those files exist at
all. They are there precisely when the last session did **not** end
cleanly: a crash, a power cut. A `-journal` left by a crash holds what is
needed to repair the database, so throwing it away can leave the safety
copy damaged, which is the one outcome this whole feature exists to
prevent.

Now: everything already moved goes back (side files first, so the database
is whole again before it carries the name the program will open), the
database returns under its own name, the pending file is left where it is,
and the start carries on with the original database. Nothing is deleted.
The message is the spec's: *"The restore has not happened. Your data is
untouched. A file next to the database is in use â close any program that
might be using it and start again."* A restore that has not happened is
always safe; a damaged safety copy is not.

The undo is now one `undoMoves()` shared with the other failure path â the
pending file that will not take the database's name â so the two cannot
drift apart, and both report through the same "could not be put back"
message when even the undo fails.

**The new test found a real trap in itself.** `aSideFileThatWillNotMoveCancelsTheRestore` (Windows-only, the same `QSKIP` as
`aFailedSwapPutsTheOriginalBack`, because forcing a rename to fail needs
Windows' file-sharing rules) first failed on `QFile::exists(journal)`
after the journal had just been asserted back in place. The cause was the
test's own earlier line: opening a database with a hot journal beside it
makes SQLite roll back and then **delete** that journal. So every
filesystem assertion now runs before anything opens a database, with a
comment saying why the order is load-bearing.

Vacuity-checked: a probe restoring the old `QFile::remove(from)` behaviour
fails that test, and `RestoreSwap.cpp` came back to the same md5.

**Â§10.2 â "Restore from a backup insteadâ¦" on the first-run setup.**

On a brand-new computer the wizard is the only screen there is, and
Settings â where Restore lives â cannot be reached until setup is
finished. Moving to a new computer would otherwise have meant inventing an
installation just to restore over it.

The button sits on the mode page, below the two choices and separated from
them, because it is not a third kind of installation: it is "do not set
this up at all, take it from a file".

**The checks are not duplicated, which was the point of Â§10.2.** The whole
sequence â choose a file, the Â§5.1 checks, the Â§5.2 confirmation,
`RestoreSwap::stage()`, the restart â moved out of
`DatabaseBackupSettings` into `app/RestoreFromBackup`, which both screens
call. They differ in exactly one argument: `showThisComputer`.

`RestoreConfirmationDialog` now takes a `std::optional<BackupSummary>` for
the left-hand column. Absent on first run, the table has one value column
instead of two â cells are *missing* rather than blank or `0`, because a
`0` beside a real number reads as a fact about an empty database rather
than as "there is nothing here yet". The difference notice is skipped too:
there is no installation for the backup to differ from, and whatever it
says the installation is, is what this computer becomes. The closing lines
change with it, from "Everything on this computer will be replaced" to
"This computer will be set up from the backup" â on first run the database
being replaced is the empty one the program made a moment ago.

On success the wizard closes itself as **cancelled**, which is exactly
right: no installation was configured there. `main()` already treats that
as "the user declined to set the application up" and exits without an
error, while the copy already starting does the swap before it opens the
database. The empty database the program created before the wizard opened
becomes that start's `before-restore-â¦` safety copy, which is harmless.
The restart is shared too, and if it cannot be launched the message says
to start the program again â the pending file is in place either way, so
nothing is lost.

`FirstRunWizard` and `InstallationModePage` gained the connection and the
data folder to reach it, both passed in rather than looked up, so only
`main()` still names the real folder (Â§6). Nothing else constructs either
of them.

**Tests.** `tst_RestoreSwap` 11 â 12 passes. New `tst_FirstRunRestore`
(3 cases): the button is on the mode page, it is on the page the wizard
starts at, and adding it left the page's own job alone â still two radio
buttons, OFFICE by default and last, VESSEL leading to the identity page.
That is what Â§10.2 asks for: the sequence behind the button is the one
`tst_RestoreSwap` and `tst_BackupFileInspector` already cover, and the
whole point was that there is no second copy of it to test. The project is
at **50 suites**. The full first-run flow is the developer's own check, on
a second computer or a fresh user account.

**File sizes.** Everything touched is under the guideline, and two files
came down: `DatabaseBackupSettings.cpp` **272 â 216** (the restore
sequence moved out) and `RestoreSwap.cpp` 182 â 222.
`RestoreConfirmationDialog.cpp` 137 â 165, `InstallationModePage.cpp`
59 â 109, the new `RestoreFromBackup` 48 + 98, `main.cpp` unchanged at 244.

**Verification.** Clean Debug and Release rebuilds, 0 warnings, **50/50
suites** in each.

**Not tagged yet.** The developer's on-screen checks come first â the
roadmap page lists them â then the tag and the module-complete entry.

---

### Certificate list â category tabs â

`docs/certificate-category-tabs-spec.md`, asked for by the developer during
the close-out. A row of tabs above the table: **All | Statutory | Class |
Equipment | Other**, each labelled with its count and turning red when
something in it needs attention.

**Â§4 â the counting is in the service, not the widget.** `build()` gained
the selected category and now also fills a `CategoryTally` per tab: the
visible count and whether that category holds anything needing attention.
Both come out of **the same pass as the rows**, which is the whole reason
they live there: numbers worked out separately from the rows they describe
are numbers that will eventually disagree with them. And filtering and
counting are decisions about what is shown, which `CLAUDE.md` Â§4 rule 3
keeps out of a widget.

Three orderings inside that pass carry the behaviour, and they are not
interchangeable:

- **Red is tallied before both filters.** Every certificate on the vessel
  votes, which is what lets the statutory tab stay red while somebody is
  standing on Class â the entire point of the colour.
- **Counts are tallied after the checkbox and before the tab filter.** So
  "Class (2)" with the checkbox ticked means two class certificates needing
  attention (Â§3), while every tab still shows its own number whichever tab
  is open.
- **The tab filter is last**, and `Unset` means All and filters nothing â
  the same pun the parameter and the All tally use, and the one category
  value no stored certificate can carry.

The five tallies are filled in before anything can fail, so a vessel that
cannot be read shows five zeros rather than no tabs. A tab that vanished
when its category emptied would move the others under the cursor.

**The widget only draws.** `CertificateCategoryTabs` (59 + 110, `ui/`) owns
the bar: it builds the five tabs, carries each category as tab data so the
selection is read back rather than inferred from a position, sets text and
colour from the tallies, and reports when the user picks a different tab.
It decides nothing. Â§4 asked for this split if the bar pushed
`CertificateListWidget.cpp` further over, and it would have.

Behaviour, all from Â§3:

- **Opens on All**, deliberately not remembered between runs â unlike the
  column widths. The first thing seen at start-up must never hide an expired
  certificate behind another tab.
- **Changing tab clears the selection** before the reload, so Renew, Delete
  and the attachment actions can never act on a row that has just been
  hidden. Cleared explicitly rather than relying on the rebuild.
- **The drill-down returns to All.** `setNeedsAttentionFilter(true)` now
  selects All *without* the tab bar's signal and then lets the checkbox's
  own `toggled()` reload â and reloads itself only when the checkbox did not
  change but the tab did. That keeps the existing "one reload, or none when
  nothing changed" property that `MainWindow::showAttentionFor()`'s own
  comment relies on.
- **Exports are untouched.** CSV and PDF still cover the whole vessel, which
  is what the four export suites passing unchanged demonstrates: a report
  handed to a third party must never be short of certificates because of
  which tab happened to be open.

**Tests â 2 new suites, 21 cases; the project is at 52 suites.**

`tst_CertificateListRows` (12, no widgets): All returns everything, each
category returns only its own, an empty category returns nothing and still
has a tab; one tally per tab in display order with the right counts; counts
identical whichever tab is selected; counts following the checkbox; red set
for the category holding an expired certificate and clear for the all-valid
ones; red unchanged by the checkbox *and* by which tab is open; and five
tallies even when the vessel cannot be read.

`tst_CertificateCategoryTabs` (9, through the real widget): five tabs in
order, opening on All, each label carrying its count, the statutory tab and
All red while Class and Equipment are not, picking a tab filtering the
table, changing tab clearing the selection, and the drill-down coming back
to All with the checkbox ticked and the expired certificate the one row
left.

**The three existing list suites pass untouched** â `tst_CertificateListWidget`, `tst_CertificateListStatus`, `tst_CertificateListColumns` â which
is Â§5's stated proof that the default view did not change.

**Vacuity check, and a comment I had to correct.** The probe I reached for
first â moving the red tally below the attention checkbox â broke nothing,
and the reason is not a weak test: the only rows the checkbox hides are the
ones that do *not* need attention, so they have no vote to cast either way.
My comment had claimed that order was load-bearing, which overstated it;
it now says what actually is. The ordering that matters is against the
**tab** filter, and the probe for that â moving the red tally below it â
failed two tests, `redFollowsTheVesselNotTheCheckbox` and
`countsAreTheSameWhicheverTabIsSelected`. The file came back to the same
md5 after each probe.

**A second thing worth recording:** `tst_CertificateListRows` first
crashed before its first test under `QTEST_APPLESS_MAIN`. There are no
widgets in it, but opening a SQLite connection needs an application object.
It uses `QTEST_MAIN` with a comment saying why, so nobody switches it back
on the reasonable-looking grounds that it tests no UI.

**File sizes.** `CertificateListWidget.cpp` **379 â 416** (259 code). The
tab code is in its own class, as Â§4 asked; the 37 lines are the wiring that
has to be in the widget â the member, its construction, the layout line,
the selection-changed connection, the two extra arguments to `build()`, and
the rewritten `setNeedsAttentionFilter()`. Reported, not forced further:
the remaining bulk is still the one constructor, and the argument against
splitting it has not changed since the housekeeping round.

`tst_CertificateListRows.cpp` is **367** (255 code), over the guideline. It
came down from 379 by extracting a `Source` fixture struct â the same shape
`AttachmentFixture` already uses, and necessary rather than tidy, since
`CertificateListRows` holds references to four repositories that a helper
function could not keep alive. Twelve tests each building six locals was
the real duplication; what is left is twelve genuinely distinct cases.

Everything else is comfortable: `CertificateListRows.cpp` 102 â 179,
its header 71 â 109, `CertificateCategoryTabs` 59 + 110,
`tst_CertificateCategoryTabs.cpp` 240.

**One small duplication left deliberately.** The four category words now
exist twice: in `CertificateCategoryTabs` for the tabs and in
`CertificateEditForm` for its combo box. Not shared, because that combo
pairs each label with the enum as item data and reads it back, which is a
different shape from labelling a tab â and a `categoryLabel()` serving both
would have to satisfy both. Worth one home if a third place ever needs
them; noted in the tabs file.

**Verification.** Clean Debug and Release rebuilds, 0 warnings, **52/52
suites** in each. No schema change, no migration.

**Not tagged.** Still the developer's call, after the on-screen checks.

---

### Category tabs â a red dot, not red text â

`docs/certificate-category-tabs-spec.md` Â§6, after the developer looked at
`0fff375` on screen.

**Why the first version passed its tests and showed nothing.** It marked a
tab by setting the label's colour with `QTabBar::setTabTextColor(index,
Qt::red)`. The *decision* was right â the tooltip "Something in this
category needs attention" appeared on exactly the right tabs, so the service
was counting correctly â but **no tab was drawn red** on the developer's
Windows 11 machine. The program uses Qt's default style, which there paints
tab labels in its own colours and ignores a per-tab text colour entirely.

The reason nothing caught it is the part worth remembering: the test asserted
`tabTextColor(index) == QColor(Qt::red)`, which reads back **the value that
was stored**, not the pixels that were painted. Qt had accepted the
instruction and filed it; the style never asked. A property-level assertion
can only ever prove that the program asked for something â and for anything
whose whole purpose is to be *seen*, that is not the same claim.

**The fix.** A small filled red circle, drawn in code with `QPainter` onto a
`QPixmap` and set with `setTabIcon()`; `QIcon()` clears it, so a tab cannot
stay marked once its category is clean. Tab icons are drawn by every style.
No image file, so no resource, no path to get wrong and no deployment step.

Three details in it:

- The dot is sized from the bar's own `fontMetrics().height() / 2`, with an
  8-pixel floor, so it keeps its proportion to the label at any font size or
  display scaling rather than being a fixed number of pixels that looks
  wrong at one of them.
- The pixmap is built at the bar's `devicePixelRatioF()` with that ratio set
  on it *before* the painter starts, so the drawing is done in logical units
  and comes out sharp on a scaled display instead of enlarged and soft.
- The bar's `iconSize()` is set to match the dot, so the style draws it at
  its natural size instead of scaling a small pixmap up to the default
  16 by 16.

A dot also does not rely on colour alone, which helps anyone who does not
distinguish red easily. The `setTabTextColor()` call is **removed**, not left
in beside the icon: a line that silently does nothing on the machine this
program runs on is worse than no line.

**Tests â what is painted, not just what is stored.**
`tst_CertificateCategoryTabs` is at 10 passes.

- `aTabWithSomethingNeedingAttentionIsMarked` replaces the colour assertions
  with `tabIcon(index).isNull()` ones, and now also asserts the tooltip is on
  exactly the marked tabs.
- `theAttentionMarkIsActuallyPainted` is new: it `grab()`s the tab bar â with
  **no style forced**, so it renders with whatever the program itself uses â
  and checks that clearly red pixels appear inside `tabRect()` for exactly
  the tabs needing attention and none of the others. On Windows that is the
  same Windows 11 style the program runs under, which makes it the test that
  would have caught the first build.

  Two things it has to get right. It looks for a pixel plainly more red than
  anything else rather than an exact `Qt::red`, because antialiasing blends
  the edge of a small shape. And it scales `tabRect()` by the grabbed
  pixmap's device pixel ratio, because the rect is in logical pixels while
  the pixmap is in device pixels â without that it would read the wrong part
  of the image on any display above 100% and quietly report nothing red.

  It sizes the bar from its own `sizeHint()` rather than showing a window:
  `grab()` needs real geometry and `tabRect()` needs the tabs laid out, and
  neither needs anything on screen. No other suite in this project shows a
  window and this one does not start.

**Vacuity-checked, and in the right order.** The render test was written and
run **first, against the unchanged `setTabTextColor()` build**, where it
failed with *"tab 'All (4)' should have shown something red"* â the
developer's screen, reproduced by a test. Only then was the icon put in.

**File sizes.** `CertificateCategoryTabs.cpp` 110 â 161,
its header 59 â 66, `tst_CertificateCategoryTabs.cpp` 240 â 297. All under
the guideline.

**Verification.** Clean Debug and Release rebuilds, 0 warnings, **52/52
suites** in each. The render test runs in both, so the mark is checked
against the style each build actually uses.

**Not tagged.** Still the developer's call, after the on-screen checks â and
this round is a reminder of why those checks are a real step and not a
formality.

---

### Certificate Control â complete â

Tagged **`certificate-control-v1.0`**. The first module is finished: the
developer's on-screen checks all passed, and what is in the application now
is what the module set out to do.

**What it does.** A fleet of vessels, each with its certificates. Every
certificate carries its own name and survey rules â there is deliberately no
type catalogue â and its status is **computed from dates at the moment of
display**, never stored: expiry severity against editable thresholds, the
annual and intermediate survey tracks, short-term extensions, and the worst
of the two shown on one row. Around that: the list screen with category tabs,
status colours, filters and remembered column widths; endorsements; renewal;
attachments with archive-on-replace and per-vessel folders; CSV import and
export with a one-vessel PDF statement; a sidebar badge, a daily toast and a
drill-down; vessel archive and restore; and database backup and restore with
an automatic daily backup.

**The shape of it.** One binary that is either an OFFICE or a VESSEL
installation, chosen once at first run, with the vessel filter applied in the
repository layer on every query rather than by any screen. UUID keys, UTC
timestamps, calendar dates as plain text, soft deletes, `origin_node` and
`revision` on every row â so that two databases that have both been written
to offline can be merged when ship-to-shore sync arrives. 11 migrations,
none ever edited after being committed. 83 .cpp and 91 .h files under `src/`,
**52 test suites**, 0 warnings in a clean Debug or Release build.

**What was dropped or deferred, decided rather than forgotten:** step 14
(Reports) â the one-vessel PDF from step 13 is enough; the audit trail
viewer; ship-to-shore sync and role-based access control, both deliberately
last and cross-module. `docs/roadmap-and-pending.md` carries the list, each
with its reason, along with the file-size debt and the one real piece of work
left behind â making the sidebar badge share `CertificateListRows`, left out
because it could change what the badge counts.

**Three things this module taught the project**, all now written into
`CLAUDE.md` or the decisions list below:

- **Â§10.1 â never run a destructive command against the real app-data
  folder.** Written after a "back up, delete, restore" sequence from outside
  the application used the plain `%APPDATA%` path while the running program
  was on a virtualized copy, and a real database was lost. It is also why
  step 15 backs up through the program's own open connection and restores by
  swapping files in the folder `Database::defaultFilePath()` returns.
- **Â§9 as amended â a class over ~300 lines hands self-contained pieces to
  small helper classes in the same layer**, rather than being exempted or
  split across two files. Eight helper classes in this module exist because
  of it.
- **A property assertion is not a proof that something is visible.** The
  category tabs' first build stored a red text colour, reported it back
  through `tabTextColor()`, passed its tests and drew nothing. Anything whose
  purpose is to be seen now gets a check on what was painted.

**And one about working this way.** Every round in this module went spec â
implementation â the developer's own check on screen, and the checks earned
their place: they are what caught the invisible red text, and the V TRE Load
Line reading "Overdue, â519 days" on a certificate that was up to date â
which turned into the "latest annual survey counts" round and a rule change
in the domain. Neither was going to come out of a test suite that only ever
agreed with the code.

**Next: Document Management**, starting as every step has, with a design
discussion before any spec.

---

### Document Management, step 1 â the library â

`docs/document-management-spec.md` Â§3 and Â§4. The second module's first step:
documents, fleet-wide or per vessel, in four categories, with every version
kept and openable.

**A second module, which is the point.** `src/modules/documents/` with
`domain/ data/ service/ ui/`, a `DocumentsModule` implementing `IModule`, and
**one line** in `ModuleRegistry` (`CLAUDE.md` Â§7). It includes nothing from
`modules/certificates/` â and the build says so rather than trusting everyone
to remember: `ShipDocuments` links `ShipCore` and nothing else, so an
`#include` of anything under the other module fails to compile. What the two
genuinely share â `ManagedFileStore`, `Vessel`, `VesselRepository` â comes
from `core/`, which is the direction dependencies are allowed to point.

**Â§3.1 â the vessel selector is a hook now.** `IModule::setSelectedVessel()`,
non-pure with an empty default. `MainWindow` calls it on every module and
learns no module's screen type to do it.

Without it the shell would need a second `qobject_cast` naming a second
module's widget, and a third for the module after that â which is not what
"adding a module requires zero changes to existing modules" can mean.
`CertificatesModule` is **not** changed: it keeps its existing direct wiring,
and moving it onto the hook is a tidy-up for its own round. The existing
selector tests pass untouched, which is what that promise looks like from
the outside.

In VESSEL mode there is no selector to announce from, so the installation's
own vessel is announced once at start-up â a module whose screen shows the
vessel's name still needs telling where there is no choice.

**Â§4.1 â migration 012.** `document` and `document_version`. A fleet-wide
document has a **NULL** `vessel_id`; no foreign key, for the same reason
`certificate.vessel_id` has none â rows will arrive from the other side of a
sync before their vessel does. "Current" is the highest live `sequence` and
is **never stored** (`CLAUDE.md` Â§6.7): a stored "is current" flag is a
second answer, free to disagree with the first.

**Â§4.2 â the files.** `<documents folder>/Fleet/<CATEGORY>/` and
`<documents folder>/<IMO>/<CATEGORY>/`, so somebody can find a document in a
file browser without the program's help â which matters for paperwork that
may have to be produced on a computer that will not start. Named
`SMS-03__v5.pdf`: the reference (or the title), the sequence, and the source
file's own extension, because the computer's normal viewer decides by
extension and that is what opens these (Â§1).

**A version is never overwritten.** Each one is a new file; `ManagedFileStore`
does the copying and adds a suffix if anything is already at that name, and
sequence numbers count past deleted rows so a number is never reused. A
vessel with no IMO number is **refused** rather than filed under an empty
name, which would collect every such vessel's documents into one folder.

The folder is in `QSettings`, not the database, for the reason the backup
folder is: it is a path on *this* computer, and in a backup it would arrive
on another machine pointing at nothing. Changing it does not move what is
already filed, and the Settings row says so when it is changed rather than
letting somebody discover it later.

**Â§4.3 â who may change what, in the repository.** OFFICE sees and edits
everything; a VESSEL sees fleet-wide documents plus its own and may change
only its own. Fleet-wide documents are **read-only on a ship** â they will
arrive from the office in step 4.

Enforced in `DocumentAccessRules`, consulted by every write and both reads.
Its own class because it is the rule rather than a detail of any one query:
spread through eight methods it would eventually be applied in seven. The
screen greys the three changing buttons for a fleet-wide row on a ship and
says why in a tooltip, but Open and Versions stay enabled â a vessel may
*read* the company's SMS, it just may not issue its own revision of it.

**Â§4.4 â the screen.** Category tabs with counts (no red marks: nothing here
has a date that can fall due), a search box filtering title or reference as
it is typed, the seven columns, and Add Document, Add New Version, Open,
Versions, Edit Details and Delete. Delete is a soft delete and the
confirmation says the files stay in the folder â an SMS record is not
something to destroy because somebody clicked the wrong row.

Counts follow the search but not the selected tab, so every tab shows its own
number whichever one is open â the same rule the certificate list's tabs
follow, implemented separately because the two modules may not share code.

**Tests â 4 suites, 42 cases; the project is at 56 suites.** All on in-memory
databases and `QTemporaryDir`s; nothing touches the real data folder, the
real documents folder or the real settings (`CLAUDE.md` Â§10.1).

`tst_DocumentScope` (9) is the one that matters most: the office sees
fleet-wide plus the chosen vessel and not another ship's; a vessel sees
fleet-wide plus its own whatever it asks for; another vessel's document is
invisible in the list, **by id, and in its history**; and a vessel cannot
add, edit, version or delete a fleet-wide document, with the stored row
checked afterwards rather than just the call refused.

`tst_DocumentVersions` (7): the first version is current, a new one makes the
old one superseded with both files distinct, numbers are never reused, and a
soft delete hides the document and its history while leaving both rows in the
database.

`tst_DocumentFileStore` (10): `Fleet/SMS` and `9074729/PLAN_MANUAL`; a vessel
with no IMO number refused; the naming rules including a reference with
`/` and `:` in it; and the one that earns its place â storing two versions
leaves **two** files, each with its own contents.

`tst_DocumentListWidget` (8): the tabs, their counts, the search, the module
hook reaching the screen through `setSelectedVessel()`, and the registry
exposing the module.

**The tests caught a real bug, and it was one this project has a comment
about.** `findById()` was written with `... OR ? = ''` to let an unscoped
OFFICE installation see everything. An empty `QString` binds as SQL **NULL**,
and `NULL = ''` is unknown rather than true â so the clause was false for
every row, and the office could not read any vessel's document at all.
`VesselRepository::findImoNumberHolder()` carries a comment about exactly
this trap on its own `excludeId`. It is now an integer parameter â `? = 0 OR
â¦` â which cannot go wrong that way, and the comment says why.

Vacuity-checked: removing the write rule fails exactly the four tests that
assert it, and the file came back to the same md5.

**Existing tests that had to change, and why.** Two, both because this round
changed what they assert about rather than because they broke:

- `tst_ModuleRegistry` asserted "exactly one module" and a sidebar of three
  rows. It now reads the module ids from the registry and counts the sidebar
  as `modules + 2`, so registering the next module needs no change here â
  which is what Â§7's promise has to mean for the shell's own tests too.
- `tst_BackupFileInspector` had `kKnownMigrations = 11`, with a comment of
  mine claiming a fixed number would keep it out of the way of new
  migrations. That was wrong the first time one landed: at 12 the seeded
  database was "newer than this program" and three tests failed for a reason
  unrelated to what they test. It now asks
  `MigrationRunner::highestAvailableVersion()`, which is what the program
  does, so it cannot drift again.

**File sizes.** `DocumentRepository.cpp` was **558** lines when first
written â which is not something to report and leave, since Â§9 exists to stop
exactly that. Two helpers came out of it, both in the same layer and used
only by it: `DocumentAccessRules` (Â§4.3's rule) and `DocumentVersionStore`
(the `document_version` SQL, including the positional column list, so the
join in `list()` and the reads share one definition). It is now **415**
(310 code) â still over, and stopping there: what is left is the eight CRUD
methods and the row mapping, which is the class, the same place
`VesselRepository` ended up.

`DocumentActions.cpp` is **306**, down from 310 by giving its five handlers
one `selectedDocument()` instead of the same six lines four times â a real
simplification rather than a size trick. Six lines over ~300, reported.

`tst_DocumentScope.cpp` (286) and `tst_DocumentVersions.cpp` (197) were one
425-line file, split along the spec's own two Â§4.6 bullets. Everything else
this round added is comfortably under: the next largest are
`DocumentListWidget.cpp` 286 and `tst_DocumentListWidget.cpp` 291.

**Verification.** Clean Debug and Release rebuilds, 0 warnings, **56/56
suites** in each.

**Not in step 1** (Â§4.7): the manual editor, generated PDFs, page printing,
packages, acknowledgements, any dates or alerts, and moving files when the
folder changes.

**Removed in the next round.** This whole step was dropped by the developer
and replaced by version 2.0 of the spec â see the entry below for why.


### Document Management, step 1 â a simple Confluence (version 2.0) â

`docs/document-management-spec.md` **version 2.0**, Â§4âÂ§7. Migrations **013**
and **014**.

**Why version 1.0 was removed.** The module shipped one round earlier as a
*file library*: upload a PDF or a Word file against a vessel or the fleet,
keep versions of it, open it in whatever program the machine uses. It worked,
and the developer looked at it and decided it was not the module this project
needs. A library holds documents somebody else wrote. What a company actually
does with an SMS manual is **write it, revise it, issue the revision to the
ships and record what changed** â and none of that is possible when the
content is an opaque file. The two were not variations on one design: one
stores files, the other stores text, and nothing of the first was reusable by
the second. So it is gone rather than kept beside it, because a module with a
file library *and* a page editor would be two half-answers to one question,
and the crew would have to know which one the office used this time.

What that cost, stated plainly in Â§4.1 and done as it says: the test
documents in the developer's database are lost, and their uploaded files stay
in the old `Documents/` folder for the developer to delete by hand â the
program no longer knows they exist.

**Migration 013 drops, it does not edit.** `migrations/012_create_documents.sql`
has already run on this machine, and a committed migration is never edited
(CLAUDE.md Â§6.6) â an installed copy would never see the correction. So 013
is a new file, `DROP TABLE IF EXISTS document_version;` then `document`
(child first, because of the foreign key), and `IF EXISTS` so a fresh install
where 012 and 013 run back to back is a no-op rather than an error that stops
the program starting. The test for this is the case the developer's own
database is in: open a database migrated to **version 12**, insert a
`document` row and a `document_version` row, run the rest of the migrations,
and assert both tables are gone with their rows. `DocumentTestSupport.h`
gained `openDatabaseAtVersion()` to make that possible â it copies the real
migration files up to version N into a temporary folder and runs
`MigrationRunner` against that, so what the test exercises is what will run
on the machine, not a hand-written copy of it.

Removed with it: 33 files (the repository, access rules, version store,
domain entity, file store, and the list, edit, versions, category-tab and
action widgets; `core/DocumentsFolder`, `app/DocumentsFolderSettings`, and
all five of its test suites), and the **Documents folder row in Settings** â
pictures now live in the database, so there is no folder to choose. Kept, as
Â§4.1 asks: `DocumentsModule`, the `ShipDocuments` library that links
`ShipCore` and nothing else, and `IModule::setSelectedVessel()`.

**The five new tables** (014), designed so that nothing derived is stored
(CLAUDE.md Â§6.7):

- `document_space` â a Manual or a Collection. `vessel_id` NULL means a
  company space; when it is set it is **UNIQUE**, which makes "one space per
  vessel, no duplicates" a guarantee the database keeps rather than a promise
  the code makes.
- `document_page` â the tree (`parent_id`, `position`) and **the draft only**
  (`draft_title`, `draft_content`, `withdraw_pending`). The published title
  and content are deliberately not copied here: two copies of the same text
  are two things to keep in step, and the stale one is always the one being
  read.
- `document_page_revision` and `document_space_revision` â **never changed
  once written.** There is no update anywhere in `DocumentRevisionStore` and
  there never will be: a published revision of a controlled manual that could
  be edited afterwards is not a record of anything.
- `document_image` â pictures, as a BLOB. In the database and not in a folder
  for two reasons this project already cares about: a page and its pictures
  are then in every backup, and in step 6 they travel to the ship in one
  package instead of arriving separately or not at all.

"Current revision", "has unpublished changes" and a manual page's revision
number are all **computed when read** â the first from the highest live
number, the second from whether the draft columns are empty, the third from
the space revision the page revision belongs to.

**Â§4.3, enforced in the repository, not on the screen.** At the office,
everything. On a ship, company spaces are readable and **read-only** (they
arrive from the office by package in step 6, and until then nothing on board
may touch them), its own vessel space is entirely the ship's, and another
vessel's space is not visible at all â not in the list and not by id, which
is the route a screen would take. The "which vessel spaces exist for me" half
is not reimplemented here: it asks `VesselRepository`, which already applies
the installation's vessel filter on every query. One rule, in one place, and
it makes "an archived vessel's space is hidden" fall out for free â hidden,
not deleted, so restoring the vessel brings its pages back with it.

Whether that rule is actually load-bearing was checked rather than assumed:
replacing `mayEdit()` with `return true` fails
`aVesselSeesCompanySpacesReadOnly` and
`aPageOfAReadOnlySpaceCannotBeCreatedOrMoved`, which is what those tests are
for.

**The screen** (Â§5): spaces top left, the page tree beneath them, the page on
the right, in splitters because a manual's page titles are long and how much
room they need is the reader's business. Breadcrumb, a revision line that
reads `Rev 3 Â· 14 Nov 2026` or `Draft â not published`, Edit and Publish, and
the unpublished-changes bar with Continue editing / Discard draft. A page
with a draft shows a marker in the tree; one marked for withdrawal is struck
through.

**The editor** (Â§6.1). A `QTextEdit` with a toolbar: paragraph style (Normal,
Heading 1â3, sized as multiples of the body font so a page looks right
whatever font the program runs with), bold, italic, underline, bulleted and
numbered lists, insert table with add and remove row and column, insert
picture, undo and redo. The emphasis buttons follow the cursor rather than
showing what was last clicked.

*Paste from Word* keeps the structure and drops the decoration. A manual
pasted out of twelve Word files by four people over six years is otherwise
twelve different-looking manuals, and the first thing a reader at sea notices
about a page is that it does not match the one before it. The cleaning is
written the safe way round: instead of listing what to strip â a list that
needs adding to every time Word learns a new property â it builds a **fresh**
character format carrying only bold, italic and underline, so only what is
named survives. Pictures are the exception, keeping their reference and size,
because a picture is not emphasis and stripping it would lose it. Tables and
lists survive as tables and lists; paragraph and cell shading, fonts, sizes
and colours do not.

*Pictures* are scaled down on the way in. **The limit chosen is 1600 pixels
on the longest side**, keeping the aspect ratio. 1024 is visibly soft on a
large screen; 2400 is roughly twice the bytes for a difference nobody sees on
a page of A4; 1600 is still sharper than anything this program prints and
keeps a manual with fifty photographs a database somebody can email. Stored
as **PNG when the picture has transparency and JPEG at quality 85 otherwise**,
so a screenshot or a diagram keeps its crisp edges and a photograph is not
stored at five times the size it needs. Pasted `data:` pictures are pulled
into the store and the HTML rewritten to refer to them, so a paste from a web
page or a recent Word keeps its pictures instead of leaving dead references.

**Publishing** (Â§6.2). A Collection publishes page by page: the page gets its
next number, the note is optional, and the draft is cleared â both or
neither, in one transaction, because a revision with the draft still sitting
there would show "unpublished changes" on a page that was just published. A
Manual publishes **the whole manual**: the dialog lists what changed and what
is being withdrawn, a note is required (a revision of a controlled manual
with no statement of what changed is not a record of anything), and the space
revision, one page revision per change, the cleared drafts and the
withdrawals all go in **one transaction**. A manual whose Rev 8 covers three
of its four changed pages is worse than one still at Rev 7.

A page that has not changed keeps the revision it had, which is the point:
publishing a manual as a whole does not reissue every page, it makes every
page's revision known.

Â§6.3's three cases for removal: a never-published page with nothing beneath
it goes straight away; a published page, or one with pages beneath it, is
confirmed first and takes its branch with it; and a **published page of a
manual is not deleted at all** â it is marked for withdrawal, stays in the
manual struck through until the next revision is issued, and can be undone
until then. The revision that removes it records the title and content it had
when it went, so "Rev 7 withdrew Chapter 6 â Towing" stays answerable. That
question is answered structurally â a page revision belonging to this manual
revision whose page is no longer in the tree â rather than from a marker
column that a later step might quietly want to mean something else.

**Three real bugs, each found by a test rather than by looking.**

1. **Binding an empty `QString` sends SQL NULL, and `NULL = ''` is
   *unknown*.** The sibling conditions were written the obvious way,
   `((? = '' AND parent_id IS NULL) OR parent_id = ?)` â which matches
   **nothing**, silently, for a page at the top of the tree. Every top-level
   page was created at position 0, and Move up reported success and did
   nothing. It is the same trap that cost a round in the certificates module
   and that `VesselRepository` carries a comment about, which is why it is
   now one named helper, `DocumentSql::siblingCondition()`, asking with an
   integer flag that cannot arrive as NULL. Caught by
   `moveUpAndMoveDownReorderSiblings`.
2. **Changing a character format invalidates the fragment you are standing
   on.** The paste cleaner walked a block's fragments and reformatted each as
   it went; the first change merged and split fragments under the iterator,
   and the invalidated fragment reported a position of whatever was in that
   memory (`QTextCursor::setPosition: Position '1074790400' out of range`) â
   so the rest of every block went uncleaned. Now the runs are **collected
   first and formatted afterwards**, which is safe because nothing here
   changes the text, only its formatting.
3. **A block carries a font and a colour of its own**, separate from any run.
   Cleaning the runs alone left Word's `<p style="color:#FF0000">` and
   `<li style="font-family:Verdana">` behind â which is what an empty
   paragraph keeps and what a list's bullet is drawn with, so a pasted
   procedure had red bullets and Verdana blank lines. The block char format
   is cleaned too now.

The first two were invisible from the outside â the tree looked ordered
because the ties happened to come back in insert order, and the pasted text
looked mostly clean because the first run of each block *was* cleaned.

**Tests** (Â§7), all on temporary in-memory databases; nothing can reach the
real one (CLAUDE.md Â§10.1). Six new suites, 51 cases between them:
`tst_DocumentMigrations` (4), `tst_DocumentSpaces` (9),
`tst_DocumentTree` (10), `tst_DocumentPublishing` (10),
`tst_DocumentImages` (9), `tst_WordPasteCleaner` (9). The five suites of
version 1.0 went with it, so the project total is **58 suites, 826 cases**.

The one worth describing is "a failed publish leaves nothing half-written",
because waiting for a full disk is not a test. It arranges the failure with a
SQLite trigger that refuses the *second* page's revision, then asserts that
the manual's revision, the first page's revision and the cleared draft are
all absent â and then **drops the trigger and publishes again successfully**,
which is what proves the failure was the trigger and not something broken for
good.

**File sizes** (CLAUDE.md Â§9). Three files came back over the guideline and
were split along real seams rather than cut to fit:

- `DocumentPageRepository.cpp` 447 â **305**, by moving withdrawal and
  deletion into `DocumentPageRemovals` (data layer, beside it, the same shape
  as `DocumentPageMoves`). Â§6.3 is a set of rules of its own, and nothing
  that only reads or edits a page needs it. It asks the repository
  `mayWrite()` rather than keeping a second copy of Â§4.3.
- `DocumentTreePanel.cpp` 430 â **279**, by moving the five buttons that ask
  the user something into `DocumentTreeActions` â the same split as
  `VesselArchiveActions` out of `VesselListWidget`. The panel draws the tree
  and knows what is selected; the actions know what each button asks. Each
  returns true when something changed, so the reload is in one place.
- `DocumentSpaceRepository.cpp` 354 â **289**, by moving the one-off setup
  step into `DocumentVesselSpaces`. Everything left answers a question about
  spaces that exist; that one makes the ones that should.

The largest file in the module is now `DocumentPageRepository.cpp` at 305.

**Verification.** Clean Debug and Release rebuilds, 0 warnings, **58/58
suites** and 826/826 cases in each. The app was not launched (the developer does the
on-screen checks).

**Not in step 1:** history, compare and restore (step 2); attachments and
search (step 3); links between pages and templates (step 4); printed output
with change bars, Record of Revisions and List of Effective Pages (step 5);
office â vessel packages and the master's receipt (step 6).


### Certificate Control v1.0.1 â anniversary dates on terms that are not whole years â

`docs/anniversary-dates-fix-spec.md`, version 1.0. A safety bug in a module
that was already finished and tagged `certificate-control-v1.0`, so this is
the first entry in this file that fixes closed work rather than adding to it.

**Found on screen, by reading the real fleet.** Not by a failing test â the
suite was green and stayed green. The developer was looking at the list.
V TRE No. 14, the S.M.C., issued 12 Jan 2026 and expiring 30 Dec 2030, gave
its intermediate survey window as 30 Sep 2028 â 30 Mar 2030, a full year
later than the correct 30 Sep 2027 â 30 Mar 2029. The same cause showed its
worse face on No. 13, the office DOC, issued 16 Jan 2026 and expiring
21 Dec 2030: the row read **Valid, 494 days**, while that certificate's first
annual window had in fact been open since 21 Sep 2026. A survey that was due
now was reported as nothing to do, which is the one failure this module
exists to prevent. Everything else it does â colours, badges, alerts, the
PDF statement â is downstream of the anniversary dates, so all of it was
wrong on those certificates and confidently so.

**The code was right and the spec was wrong.** `termInYears()` counted the
whole years between issue and expiry and rounded down, which is exactly what
`certificate-control-spec.md` Â§4.5 told it to do. 12 Jan 2026 â 30 Dec 2030
is two weeks short of five years, so the term came out as 4 and the list was
expiry â 3, â 2, â 1 years: 30 Dec 2026 was simply missing. Every later
anniversary then sat one place too early, so `anniversaries.at(1)` and
`.at(2)` â which Â§4.5 means as the 2nd and 3rd anniversaries, and which are
what the intermediate window is anchored to â were really the 3rd and 4th.
That is why the error was exactly one year and not something ragged: an
off-by-one in a list of yearly dates.

**The rule as it should always have read.** Under SOLAS and the HSSC the
anniversary date is the day and month of the certificate's expiry date, in
each year of its term â and the term is counted to the **nearest** whole
year, six months or more rounding up.

Rounding, rather than "every date with the expiry's day and month after the
issue date", because the issue date sits up to about three months either side
of that day and month in ordinary practice, and the two sides want opposite
answers:

- a renewal survey done within the three months before expiry produces a
  certificate that runs from the old expiry date, so it is issued *before*
  its own term starts â issue 1 Jun 2025, expiry 21 Jun 2030. 21 Jun 2025 is
  where that term begins, not an anniversary needing a survey;
- a certificate issued late, or after a short-term extension, starts up to
  three months *after* that day and month â issue 12 Jan 2026, expiry
  30 Dec 2030. 30 Dec 2026 **is** its first anniversary.

Rounding to the nearest year gets both right. Rounding down, which is what
the program did, loses the first anniversary of the second kind; taking every
matching date after the issue date would invent one for the first kind.

**The change is four lines of arithmetic** in `SurveySchedule.cpp`: after the
whole years are counted as before, the part year that is left over is
measured, and six months or more of it rounds the term up. It asks the
question by comparing the expiry date against `issueDate + years + 6 months`
rather than by counting days, so it stays a calendar question â months are
not all the same length, and `QDate::addMonths` already clamps a day the
target month does not have, which is the behaviour Â§4.5 asks for and the
29 February case depends on. `anniversariesOf()` keeps its shape exactly.

The reasoning above it is longer than the code, deliberately: the next person
to read four lines of date arithmetic will want to know why it rounds, and
the answer is a fact about how certificates are issued, not about C++.

**What else calls it â asked, not assumed.** `termInYears()` is file-local,
in the anonymous namespace of `SurveySchedule.cpp`, and has exactly **one**
caller: `anniversariesOf()`. That in turn has exactly one caller in
production, `CertificateState.cpp`. Everything downstream takes the list as
it is given and recomputes nothing â `evaluateAnnual`, `evaluateIntermediate`,
the REPLACES_ANNUAL rule, the days-left and due-date rules, attachment naming
under addendum 2 Â§7, the CSV export, the sidebar badge and the daily toast.
The only other year arithmetic anywhere in the module is
`CertificateEditForm`'s default expiry of today + 5 years, which is a
convenience in a form and not a rule. So one four-line fix reaches all of it,
which is what Â§4 of CLAUDE.md is for: the rule had exactly one home.

**Nothing to repair in the database.** Status, days remaining and survey
windows are never stored (CLAUDE.md Â§6.7), so there is no migration and no
data to correct: every row works itself out again the next time it is shown.
Certificates whose issue date is a whole number of years before expiry â the
great majority, and every one the existing suites were built on â do not move
at all. The ones that move are those issued a little after the expiry's day
and month, and they gain back the first anniversary they were missing.

One of those was already in the suite: No. 12, the Load Line certificate,
issued 29 May 2022 and expiring 09 Mar 2027, which is four years nine months
and now reads as a five-year term with anniversaries from 09 Mar 2023 instead
of a four-year term from 09 Mar 2024. Its assertions are unchanged â the one
recorded survey, 12 Apr 2026, covers the last anniversary either way â but
its comment said "four whole years", so the comment was corrected, a local
named `third` that is now the last of four was renamed, and the real
anniversary list is asserted outright so the two questions stay separable.

**Tests** (Â§5): a suite of its own, `tst_CertificateAnniversaryDates`, 8
cases. Not more cases in `tst_CertificateStateSurvey`, which is 285 lines and
would have gone past the ~300-line guideline (CLAUDE.md Â§9) â the same split
that already put `tst_CertificateStateSurveyMatching` in a file of its own.
That suite asks which anniversaries one survey accounts for, this one asks
what the anniversaries are in the first place, and the original keeps the
window, severity and days-left rules.

Both real certificates are in it with their real dates and the real date the
developer was looking at them on, and both were **proved to fail against the
unfixed code before the fix was written**: 3 anniversaries where 4 were
expected, the S.M.C.'s window a year late, the DOC's 494 days. Each asserts
the old answer is gone as well as the new one being right, so neither can
quietly start passing against a term counted the old way.

The other six fence the rule in from both sides: the exact five-year term
(must not move), the early renewal that must **not** gain 21 Jun 2025, the
certificate issued after an extension, the rounding boundary from each side
(four years six months rounds up, four years five months down), a 29 February
expiry that clamps to 28 February in the three non-leap years, and short
terms under 18 months that still have no anniversaries at all. Four of those
six passed against the old code too, which is the point of them: they are
what says the fix moved only what it should.

None of them uses the shared `anniversary()` test helper, which works a term
out from the difference of the two years and would make the same mistake the
fix is about. Every date is written out literally, so a test cannot agree
with the code about a wrong answer.

**No existing assertion had to change.** 59 suites and 836 cases, up from
58/826: the one new suite and its ten cases, nothing else. The only edits to
an existing test were the Load Line comment, the rename, and one assertion
*added*.

**Verification.** Clean Debug and Release rebuilds from empty build
directories, 0 warnings, **59/59 suites and 836/836 cases** in each. `dist\`
redeployed with the exe copied first and `windeployqt` after it. The app was
not launched (the developer does the on-screen checks). Tagged
`certificate-control-v1.0.1`.


### Document Management, step 2 â history, compare and restore â

`docs/document-history-spec.md`, version 1.0. **No schema change** â step 1
already stored every revision and never alters one, so this step only reads
them. Step 1 passed all seven of the developer's on-screen checks first.

**What it gives the developer.** A History button on the page, listing every
published revision newest first with its number, the manual revision it
belongs to, the date, who published it and the note; a Record of Revisions on
a Manual space; an inline comparison of any two revisions, or of a draft
against what is published; and Restore, which puts an old revision back into
the **draft**.

**The comparison is in the domain layer, and that is the point of this step.**
`DocumentDiff` and `DocumentBlocks` are pure functions of two pieces of
content: no widgets, no database, no screen (CLAUDE.md Â§4 rule 1). Not for
tidiness â step 5 has to print the same changes as change bars in a PDF, and a
comparison that only knew how to colour a QTextEdit would have to be written
twice and would then disagree with itself. What it returns is *what changed*;
painting that is `DocumentDiffRenderer`'s job and printing it will be step 5's.

How it works, in the order Â§4.3 sets out:

1. **Blocks in reading order.** Qt's own rich-text document does the reading:
   a recursive walk of frames, with a table's cells taken row by row, gives
   paragraphs, headings, list items, table cells and pictures in the order a
   person reads them. Hand-rolling an HTML parser to find them would have been
   far worse, and QTextDocument is not a widget â the same ground on which Â§4
   rule 1 already permits `QString` and `QDate`.
2. **A longest-common-subsequence match on block text**, so a paragraph
   inserted in the middle is **one** insertion and everything after it is
   untouched. A block is matched on its words and its picture, deliberately
   **not** on its formatting, which is what lets the next rule exist.
3. **Word by word inside a changed block**, with each word carrying the space
   that follows it so that joining the pieces back together reproduces the new
   text exactly. A test asserts that both ways round: the kept and added
   pieces rebuild the new text and the kept and removed pieces rebuild the old
   one. A comparison that quietly rewrote the page it was showing would be
   worse than no comparison.
4. **Same words, different formatting â "formatting changed"**, from a
   signature of the block's heading level, alignment, indent, list style and
   the font and colour of every run, including the block's own character
   format â which is where a paste from Word leaves a font on an empty
   paragraph and on a list's bullet.

Two blocks that end up paired are only compared word by word when they still
have **a third of their words in common**, or when both are four words or
fewer. Below that they are reported whole, as a removal and an addition: Â§4.3
is explicit that a wholesale replacement reads better that way, and a
word-by-word comparison of two unrelated paragraphs marks every word of both,
which tells a reader less than showing them. The short-block exception is what
makes an edited table cell â "Monthly" becoming "Quarterly" â read as a change
to that cell.

**The proof the matching is load-bearing** (Â§7). The "paragraph inserted in
the middle" test is easy to pass by accident, so the suite also contains a
naive position-by-position comparison â written in the test file and nowhere
near the program â and asserts what it gets wrong: four marks instead of one,
claiming the untouched Chapter 2 lost the word "responsibilities" and gained
"definitions" because Chapter 1A now sits where it used to. The same two pages
through the real comparison leave that block `Unchanged`.

**Painting it** (Â§4.2), inline on the newer version rather than side by side:
it reads like the page itself, works at any window width, and is the shape the
printed change bars will take. Added text gets a green background; removed
text is struck through in red and left where it stood; a paragraph whose
formatting changed gets a blue bar beside it and the words "formatting
changed"; and a picture that was added, removed or replaced goes in a
**bordered frame** with a label saying which.

Two implementation notes worth keeping:

- The marks are applied in **two passes**, and the order is the whole trick:
  colours first, because changing a colour moves nothing, and then the
  insertions **from the end of the page backwards**, because inserting text
  shifts everything after it and would otherwise invalidate every position
  still to be used.
- A block of a QTextDocument **cannot be given a border**, so the margin bar is
  a character (â) with room made for it, and a picture's box is a real
  bordered `QTextFrame` that the picture is lifted out of the page and put
  back inside. A removed picture can still be shown inside its box, because
  `document_image` is never changed â the old revision's picture is still
  there to draw.

**Reading is allowed everywhere; restoring is not.** A vessel may open a
company manual's history, view any revision and compare any two â that is
reading, and the office is where the manual is written. Restore is refused in
`DocumentRestorer`, not merely greyed on the button (Â§5), and the history
reader goes through the space and page repositories for every question, so
another vessel's history is unreadable by page id **and** by revision id,
which are the two routes a screen would take. A test asserts all three.

**Restore never publishes.** It copies the revision's title and content into
the page's draft and stops there: the page then has unpublished changes, the
editor can look and adjust, and it goes out the normal way â on its own in a
Collection space, or as part of the manual's next revision. A Restore that
published by itself would put a manual at Rev 9 with no statement of what
changed and a page back in force that nobody had agreed to. The suite checks
the whole of that: the draft lands, nothing is published, the revision in
force is still the one it was, and when the restored draft *is* published it
becomes the next revision while Rev 1 keeps its id, number and note.

A page **withdrawn** from a manual is deliberately not restorable (Â§6). Its
revisions stay readable through the Record of Revisions, but bringing a
withdrawn section back is a decision with consequences for the manual's next
revision, so it waits for a step that can state them. The refusal comes from
asking whether the page is still in the tree before asking the write rule â
which leaks nothing, because `findById` already applies Â§4.3's visibility, so
a page in a space this installation cannot see gives the same answer as a page
that is not there.

**One real gap, and a UI test is what found it.** In a Manual space the note
belongs to the **manual's** revision â a manual is published as a whole with
one statement of what changed â so a page revision of a manual has no note of
its own, and the history table's Note column came back empty. Every
repository-level test had passed. The reader now carries the manual
revision's note alongside, and the entry's `shownNote()` is the page's own
note or the manual's when the page has none; the immutable page revision is
not rewritten to pretend it has one. That is exactly the class of thing the
category-tabs round learned the hard way, and the reason a dialog-level test
was written at all.

**Tests** (Â§7), 64 suites and 880 cases, up from 59/836 â five new suites and
44 cases:

- `tst_DocumentDiff` (11) â the comparison, with **no database at all**:
  identical content, one changed word, a paragraph inserted in the middle, the
  naive-comparison proof, a paragraph removed, an unrelated replacement,
  formatting-only, a picture added, removed and replaced, an edited table
  cell, a list item added, and the pieces rebuilding both texts.
- `tst_DocumentDiffRendering` (8) â that the marks actually land on the page:
  the added background, the removed words struck through *in place*, a removed
  paragraph put back between the two it stood between, one removed from the end
  appended, the bar and the note with room made for them, the bordered box
  around a replaced picture, and that the untouched text of the page comes
  through the painting unchanged.
- `tst_DocumentHistory` (6) â the reader: newest first, the manual revision
  number and note, Compare with previous, the Record of Revisions marking new,
  changed and withdrawn, Compare with published marking exactly the draft's
  changes, and another vessel's history being unreadable.
- `tst_DocumentRestore` (4) â Â§5, including that nothing is published and that
  a withdrawn page's revision is readable but not restorable.
- `tst_DocumentHistoryUi` (5) â the two screens: the columns Â§2 asks for and in
  that order, no Manual rev column in a Collection space, Restore from the
  dialog really writing the draft, Restore greyed while View and Compare are
  not, and the Record of Revisions tree with its pages under each revision.

**File sizes** (CLAUDE.md Â§9). `DocumentDiffRenderer.cpp` came back at 326 and
was split: the walk that decides **where** each mark goes stayed, and **what**
a mark is went to `DocumentDiffMarks` â a seam that earns its keep rather than
one that merely fits, because step 5 replaces the marks and keeps the walk. The
largest production file in the module is still `DocumentPageRepository.cpp` at
305, unchanged by this round; the new ones are 295, 285 and 283, and
`DocumentTreePanel.cpp` went 279 â 294 for one button.

`tst_DocumentHistory.cpp` reached 565 lines and was split along the seam the
spec itself draws â reading in that file, restoring in `tst_DocumentRestore` â
with the shared fixture moved to `DocumentHistoryTestSupport.h` so step 1's
suites do not start depending on step 2's classes to compile. Two new test
files sit a little over the guideline at 348 and 346, in line with the suites
already there (`tst_DocumentPublishing.cpp` is 479); neither was cut further,
because there is no seam left in them worth cutting.

**Verification.** Clean Debug and Release rebuilds from empty build
directories, 0 warnings, **64/64 suites and 880/880 cases** in each. `dist\`
redeployed with the exe copied first and `windeployqt` after it. The app was
not launched â the developer does the on-screen checks.

**Not in step 2:** restoring a withdrawn page, comparing two different pages,
comparing a whole manual at once (Â§6); attachments and search (step 3); links
and templates (step 4); printed output (step 5); office â vessel packages
(step 6).


### Document Management, step 3 â attachments and search â

`docs/document-attachments-search-spec.md`, version 1.0. Migration **015**.

**Attached files are in the database**, decided with the developer and unlike
certificate attachments, which are files in a folder. Two reasons specific to
manuals: every backup then holds them â there is a test that a backup made
with a 50 KB drawing in it gives that drawing back **byte for byte** â and in
step 6 a manual travels to a vessel inside one package with its pages. A
folder beside the database is a folder that arrives separately, or not at all.

**Attachments follow draft â publish**, because an attached form in a manual
is a controlled document (Â§1.2). Attaching a file, uploading a new version or
marking one to be removed is an unpublished change to the page, exactly like
editing its text; reading the page shows the files **as published**; and each
published revision records which versions it was issued with, in
`document_page_revision_attachment`. That last table is what makes the rest
work: the history of Rev 2 hands out Rev 2's form, Compare can say
"Fire_drill_form.docx v2 â v3 Â· Muster_list.pdf added Â· Old_form.doc
removed", and Restore puts an old revision's whole set back into the draft.

Three storage rules worth stating:

- **Versions are immutable.** Uploading a new one writes another row. So
  making v1 current again â which is what Restore does â adds a *copy* of v1
  as the newest version, exactly as restoring text makes the old content the
  current draft. The test asserts the copied bytes and the note "Restored v1".
- **Removal waits for a revision.** A published file is marked, stays in the
  list struck through, and leaves when the page's next revision is published;
  it can be undone until then. A file that has never been published has no
  revision for its removal to be recorded in, so that one goes now â
  soft-deleted, and the confirmation says which of the two is about to happen.
- **25 MB, refused before anything is written.** The rule and its wording are
  in the domain (`DocumentAttachmentLimits`), so both are testable without a
  database, and the refusal says what to do instead. The test uses one byte
  over the limit and one byte under it, and then checks that no row, no
  version and no blob were written.

**The trap this round had to avoid.** A page can now be published because one
of its *files* changed, with nobody having touched the words â and the
publisher took the draft as the new text. An empty draft would have published
a blank page. `DocumentRevisionWriter` keeps the published text when there is
no draft, and a test publishes a manual whose only change is an attachment and
then asserts the page still says what it said, and that search still finds it
by its words.

That writer is also where this round's one refactor came from: publishing one
page as one revision now does four things (the revision, its plain text, its
index row, its attachment set), and both kinds of publishing do it. Doing
those four in two places is how two places start to differ, so it is one
place, called by `publishPage` and by the manual loop. `DocumentPublisher`
came out of the round at 279 lines rather than well over 300.

**Search** (Â§2). A box above the spaces list; at least two characters and
Enter; results in place of the tree, each with the space it is in and a few
words either side of the match; Clear goes back to the tree. Titles (drafts
included), the text of each page's **latest published** revision, and
attachment names and descriptions. Unpublished draft text is not searched â
it is not the document yet â and a draft-only page is found by its title.

**FTS5 is there, and is used â for the immutable half only.** Â§2.3 said to
check rather than assume, so `tst_DocumentSearchIndex` creates a real
`CREATE VIRTUAL TABLE â¦ USING fts5` and matches two words through it: the
SQLite in this project's Qt is 3.53.0 and has it. The answer shaped the
design:

- Revision text goes through an FTS5 index. That text is **immutable**, so an
  index over it can never be wrong â it can only be *missing*, which
  `fillInMissing()` repairs at every start. It is also the only part big
  enough for an index to matter, and FTS5 matches **words** rather than
  substrings, which is the behaviour a manual wants: "drill" finds drills and
  drilling, and does not find a word that merely contains those letters.
- Titles and attachment names are matched **directly**, with LIKE. They change
  whenever somebody types, and a second copy of a mutable thing is a copy that
  can be stale. A search that quietly misses a page is worse in this program
  than a search that takes a moment, and these are short fields: there is no
  number of them at this module's size that makes scanning them slow.

Two things about that to put to the developer rather than bury. The FTS5
table is **the one table in this project with no audit or sync columns**
(CLAUDE.md Â§6.5), because it is an index and not a table of record: it holds
no fact of its own, nothing syncs it, and it is rebuilt from
`document_page_revision` whenever a row is missing. And `plain_text` on that
revision is the one **stored derived value** Â§6.7 has no quarrel with, for the
reason Â§6.7 itself gives â the row it belongs to is never edited, so it cannot
go stale, unlike a certificate's status. Both are written into the migration's
comments where the next person will meet them.

A vessel never finds another vessel's page: the query asks
`DocumentSpaceRepository` which spaces are visible, which is the one place
that rule lives, and a test checks it by page text, by title and by
attachment name.

**Opening a file** (Â§1.4). There is no file to open in place â the bytes are
in the database, which is the point â so Open writes a copy into a folder of
the program's own under the computer's temporary location, opens that, and
**says it is a copy**, because a change made to it would otherwise be lost
without a word. Each version gets its own sub-folder, so opening v1 and v2 of
one form does not have them overwrite each other and a file still open in
Word never blocks the next copy. The folder is emptied when the program closes
and again at the next start, since a crash leaves copies behind.

The folder is **passed in from the module and never worked out further down** â
the rule CLAUDE.md Â§10.1 exists for. Every test passes a `QTemporaryDir`, and
one of them asserts that the copy landed inside the folder it was given.

**One crash, found by a test.** `writeTemporaryCopy()` cleared its
out-parameter before checking it for null, so a caller that did not want the
path back â which the signature allowed â segfaulted. Every other optional
out-parameter in this project is guarded; this one now is too, and defaults to
`nullptr` so the signature says it is optional.

**Tests** (Â§3), 70 suites and 924 cases, up from 64/880 â six new suites and
44 cases:

- `tst_DocumentAttachments` (8) â the draft â publish story: attaching makes
  the page unpublished, publishing records exactly that version, a new version
  is not published until the page is, removal waits for the revision and can
  be undone, a never-published file goes now, and an old revision still hands
  out the version it was published with.
- `tst_DocumentAttachmentRules` (3) â the refusals: over the limit (with
  nothing half-written), empty, and a vessel changing a company space's files,
  which also checks that Open and Save asâ¦ still work there.
- `tst_DocumentAttachmentPublishing` (5) â a manual: a page whose only change
  is a file is listed by Publish revisionâ¦ and keeps its text; Compare lists
  the three kinds of attachment change; Restore brings back an old set and
  marks a file the old revision did not have.
- `tst_DocumentAttachmentFiles` (6) â Open writes a copy in the right place
  and nowhere else, two versions do not collide, cleanUp empties the folder,
  Save asâ¦ writes where it is told, the refusal's own wording, and the
  backup's byte-for-byte test.
- `tst_DocumentSearch` (8) â what a search finds: title, published text, not
  draft text, attachment name and description, every word required,
  case-insensitive, one letter finds nothing, and another vessel's page never.
- `tst_DocumentSearchIndex` (3) â the FTS5 proof, the fill-in for revisions
  published before 015, and the index repairing itself when a row goes
  missing.

**File sizes** (CLAUDE.md Â§9). Two files came back well over and were split
along seams that earn their keep: `DocumentSearchIndex.cpp` (359) into
maintaining the index and `DocumentSearchQuery` asking it â different callers,
different moments â and `DocumentsWidget.cpp` (343) by moving Save, Discard
and Publish into `DocumentPageActions`, the fourth of this module's small
action classes beside the tree's, the history's and the attachments'. The
attachment repository split three ways as the pages did in step 1: the files,
`DocumentAttachmentVersions` for the versions and their bytes, and
`DocumentAttachmentRemovals` for taking one away.

The module's largest production file is now `DocumentAttachmentRepository.cpp`
at 310, with `DocumentTreePanel.cpp` at 307, `DocumentHistoryDialog.cpp` at
306 and `DocumentPageRepository.cpp` unchanged at 305 â all inside the "~300"
the rule is written as, and reported rather than contorted.

On the test side, `tst_DocumentPublishing.cpp` went **479 â 420** without
losing a case: the eleven copies of its eight-line setup became one shared
`Stack`, which is also what every constructor change in this round would
otherwise have had to be applied to eleven times. The two step 3 suites that
came back over 400 were split as described above.

**Verification.** Clean Debug and Release rebuilds from empty build
directories, 0 warnings, **70/70 suites and 924/924 cases** in each. `dist\`
redeployed with the exe copied first and `windeployqt` after it. The app was
not launched â the developer does the on-screen checks.

**Not in step 3:** restoring a file that a later revision removed, which is
the same question as restoring a withdrawn page and waits with it; searching
the text inside attached files, which needs libraries this compiler cannot
build (the search box's tooltip says so); links between pages and templates
(step 4); printed output (step 5); office â vessel packages (step 6).


### Documents â a file-only change is an unpublished change â

`docs/documents-layout-spec.md` Â§1, shipped on its own ahead of Â§2's layout
work. No schema change.

**What the developer saw.** He added a file to page 1.2 and got no "This page
has unpublished changes" bar and no marker in the tree. Publish revisionâ¦
listed 1.2 as changed â correctly â but its Compare button **did nothing at
all** when pressed.

**One question, four answers.** "Does this page have unpublished changes?" was
answered with `page.hasDraft()` â the **text alone** â in four places, while
`DocumentPublisher::pendingChanges()` answered it properly by also counting
attachment changes. So the publish list was right and everything around it was
wrong:

| Where | What it cost |
|---|---|
| `DocumentPageView::updateBar()` | no unpublished-changes bar |
| `DocumentTreePanel::reload()` | no â marker and no tooltip in the tree |
| the Collection page's Publish button | **a page whose only change was a file could not be published at all** â not yet hit, same cause |
| `DocumentHistoryActions::compareDraftWithPublished()` | returned silently: Compare did nothing |

Four copies of one question is how four answers happen, so now there is one:
`DocumentPageStatus`, in the service layer because it spans the page's draft
and its attachments and neither repository owns the other. The publisher asks
it too â shared, not copied, which is what Â§1.3 required â and that let the
publisher drop its own attachment dependency. `DocumentPageState` gained
`unpublishedChanges`, filled in by `DocumentPageStatus::stateFor()` so that
nobody can hand the page view a state with that answer missing, which would
look exactly like a page with nothing outstanding.

One `hasDraft()` stays, in `DocumentPageView::startEditing()`: there the
question is "is there draft **text** to edit", which is a different question,
and a page whose only change is a file should open its editor on the published
words. Agreed with the developer and written into the comment.

**A fifth mistake, found by the test rather than on screen.** With the four
sites fixed, Compare opened â and said "Nothing has changed between these
two." The comparison dialog overwrote its own legend whenever the *text* was
unchanged, throwing away the line listing the files. A page whose words are
the same and whose form went from v1 to v2 has changed; it now says so, and
Â§1.3's legend reads "Text unchanged Â· SM 73.docx v1 â v2".

**Nothing in this module fails silently** (Â§1.3). `compareDraftWithPublished()`
was split: `draftComparisonFor()` returns the dialog or the reason there is
nothing to compare, and the caller shows that reason. Eight "the thing has
gone" paths in `DocumentAttachmentActions` and three in
`DocumentRevisionsDialog` that returned without a word now say so. The guards
that correspond to a disabled or hidden button are left as guards â they
cannot be reached by a click.

**Tests** (Â§1.4): `tst_DocumentUnpublishedChanges`, 6 cases, **UI-level on
purpose** â every mistake above passed the repository tests, because the data
was right and four screens asked it the wrong question. They assert the bar,
the marker, the Publish button (and that it really publishes), the legend, and
that Compare with nothing outstanding says so.

The last case is **exactly what the developer did**: page 1.2 of a Manual
space, only its attached file changed, open Publish revisionâ¦, press Compare
for 1.2. It finds the Compare button on 1.2's row, clicks it, checks the
dialog asked for that page, and then checks what the screen makes of the
request â a comparison whose legend names the file.

They are asserted with `isVisibleTo()` rather than `isVisible()`: a view that
is never shown has no visible children at all, and what is being tested is the
bar's own state inside the view.

**Proof that each test is load-bearing.** The tests call the new shared
answer, so they cannot be compiled against the tree as it was. Instead each
site was switched back to `page.hasDraft()` one at a time â the probe
technique this project already uses â and the failures recorded:

| Site reverted to the old expression | Cases that then fail |
|---|---|
| the unpublished-changes bar | `theBarIsShownForAFileOnlyChange` |
| the Collection Publish button | `aCollectionPagesPublishButtonIsEnabledForAFileOnlyChange` |
| the tree marker | `theTreeMarkerIsShownForAFileOnlyChange` |
| `draftComparisonFor()` | `compareFromTheBarOpensAndNamesTheFile`, `theDevelopersCase_compareFromThePublishRevisionDialog` |
| the legend overwrite (the fifth mistake) | the same two, on the legend's text rather than the dialog's existence |

Each probe fails exactly its own case and nothing else, and the restored tree
is green â so no test is passing by accident and none of them overlap.

**No existing assertion had to change.** 71 suites and 932 cases, up from
70/924: the one new suite and its eight cases, nothing else touched.

**Verification.** Clean Debug and Release rebuilds from empty build
directories, 0 warnings, **71/71 suites and 932/932 cases** in each. `dist\`
redeployed with the exe copied first and `windeployqt` after it. The app was
not launched.


### The window and the Documents screen, rearranged â

`docs/documents-layout-spec.md` Â§2, shipped on its own after Â§1. No schema
change, and **no behaviour change that was not asked for**: this is placement.

**The window** (Â§2.2). One header row, and the chosen screen filling
everything under it:

```
[Documents â¾]  [Vessel: V TRE â¾]   â  90 certificates need attention Â· 4 vessels   ð Searchâ¦
```

- **The section drop-down replaces the sidebar.** The same sections, in the
  same order â Vessels (the vessel's own page on a VESSEL installation), each
  module by `displayName()`, Settings â and the certificates count still rides
  on its entry: "Certificates (90)". The sidebar was a column of four words
  taking width from every screen for the whole session.
- **The vessel selector is shown only for a section that uses it.** New
  `IModule` virtual, non-pure, `true` by default: `usesVesselSelector()`.
  Documents returns false, because a space already says which vessel a page
  belongs to and a second selector above it would be a question nobody asked.
  **`CertificatesModule` is not changed** â it overrides neither new virtual
  and gets the defaults, which `tst_ShellLayout` asserts, because that is the
  only way a test can say at run time that a module was left alone.
- **A one-line attention line replaces the start-up banner.** Always current:
  rebuilt from the same sweep that writes the counts, so the line and the
  sections cannot disagree and neither can go stale while the window is open.
  Hidden entirely when nothing needs attention. Clicking it opens the same
  per-vessel rows with the same View buttons as a drop-down panel â the list
  behind it is still `AlertBanner`, which is why View does exactly what it did.
- **Each module may contribute a header widget**: new `IModule` virtual,
  non-pure, `nullptr` by default. Documents returns its **search box**;
  Certificates returns nothing. Made once at start-up and shown one at a time,
  so switching sections does not rebuild a search box and lose what was typed
  in it â which `tst_ShellLayout` checks by typing, leaving and coming back.

**A behaviour change the developer should confirm.** The banner was shown once
a day: `last_alert_toast_date` was recorded the moment it appeared, and a
second window that day stayed silent. A line that is permanently on screen has
nothing to suppress, so **the shell no longer reads or writes that date**, and
Â§2.2's "it stays one line at start-up" is how alerts-spec.md Â§8's "show it at
start-up" is met now. The column and
`AppSettingRepository::recordAlertToastShown()` are left alone â removing a
stored setting is a decision of its own, and its own repository test still
covers it.

**The Documents screen** (Â§2.3).

- **Left:** the **Space drop-down** at the top with a `[+]` for a new page and
  a `[â¯]` menu for the space (New spaceâ¦, Renameâ¦, Deleteâ¦, office only), and
  under it the page tree using all the remaining height.
- **Right-click the tree:** New page, New child page, Move up, Move down,
  Move toâ¦, Delete / Withdraw, Undo withdraw â all seven of the buttons that
  were stacked under it, which took the height a manual's chapters needed to
  offer things only ever done to the page under the pointer. Right-clicking
  empty tree area offers New page and nothing else, because nothing else makes
  sense there. Right-clicking a page selects it first, so every action acts on
  what was clicked.
- **Right:** a toolbar row above the page â Edit, History, and then **Publish**
  (a Collection page) or **Publish revisionâ¦** and **Revisionsâ¦** (a Manual
  space), which moved up from under the tree. Publishing a manual is still the
  tree's to carry out, because it covers every page of the space; the toolbar
  only asks.
- **Attachments** fold: "â¸ Attachments (2)", folded when the page has none, and
  Add file plus a `[â¯]` menu (Upload new version, Open, Save as, Versions,
  Remove) that is also the right-click menu of a row.
- **Every divider is a `QSplitter` and its position is remembered**, as are the
  five dialogs' sizes (Â§2.4), which now open at about 70% of the window the
  first time instead of Qt's own small guess.

**Two bugs this found.** Neither was visible before the controls moved:

1. **`AlertBanner::clearRows()` deferred its deletions.** It had always called
   `deleteLater()`, which was harmless while `populate()` ran exactly once per
   window â but the attention line is rebuilt whenever a count changes, and the
   old rows stayed alive as children until the event loop ran. Two vessels
   became four and then six. Caught by the existing drill-down test once the
   line started refreshing.
2. **The attachments panel asked a never-shown widget whether it was visible**
   to decide whether it was folded. `QWidget::isVisible()` is false for every
   child of a window that has not been shown yet, so the section stayed folded
   on a page that had files. It keeps the answer itself now. The same trap the
   Â§1 tests had to work around with `isVisibleTo()`.

**Every existing assertion that changed, and why.** The spec asked for this
list, and the alert suite is most of it.

| Test | What changed | Why |
|---|---|---|
| `tst_ModuleRegistry::sidebarShowsVesselsPlusEveryModule` â `sectionDropDownShowsVesselsPlusEveryModule` | `QListWidget` "navigationSidebar" â `QComboBox` "sectionSelector"; `item(i)->text()` â `itemText(i)`; `currentRow()` â `currentIndex()` | The widget changed, the claim did not: same sections, same order, Vessels first and Settings last |
| `tst_ModuleRegistry::settingsEntryIsPresentInVesselModeToo` | same two lookups | ditto |
| `tst_Alerts::nothingOutstandingMeansNoBannerAndNoBadge` â `â¦NoAttentionLineAndNoBadge` | asserts the attention line is hidden rather than the banner | the banner is not the thing that shows at start-up any more |
| `tst_Alerts::oneVesselOutstandingInOfficeMode` | adds assertions on the line's wording; keeps the View-button count and the badge | the line is new; the list behind it is not |
| `tst_Alerts::viewOnOneVesselLeavesTheOtherRowsAlone` | "the banner stays up after a drill-down" â "the panel gets out of the way", plus the other row and the line's text | a strip across the window could stay; a drop-down panel over the screen somebody just asked to be taken to cannot. What the test is *about* â acting on one row disturbs no other â is asserted unchanged |
| `tst_Alerts::bannerStaysHiddenWhenAlreadyShownToday` â `theAttentionLineShowsWhateverTheOldToastDateSays` | **inverted** | the once-a-day suppression has no meaning for a permanent line; the old assertion would now be asserting a bug |
| `tst_Alerts::badgeStillCountsOnADayTheBannerStaysSilent` | asserts the line is visible as well as the count | the count never depended on the toast date, and now neither does the line |
| `tst_Alerts::nothingOutstandingLeavesTheToastDateUntouched` | unchanged assertions, stronger reason | still true, and now true because the shell never writes that date at all |
| `tst_Alerts::showingTheBannerRecordsTheDateImmediately` â `theShellNoLongerRecordsAToastDate` | **replaced**: asserts no date is written, and that a second window still shows the line | the behaviour it protected is deliberately gone; asserting the opposite is what stops the old suppression lying in wait |
| all of `tst_Alerts`'s sidebar lookups | `sidebarOf()` â `sectionsOf()`, `currentRow()` â `currentIndex()` | the widget changed |

Nothing else in the suite needed a line changed. No documents test touched the
tree's or the space panel's buttons â they were never covered â which is why
`tst_DocumentLayout` now asserts, by name, that all seven tree actions and all
five attachment actions survived the move to menus.

**Tests**: 73 suites and 947 cases, up from 71/932 â two new suites and 14
cases. `tst_ShellLayout` (5): the vessel selector shown for Certificates and
hidden for Documents and on Vessels and Settings, the search box in the header
only on Documents and keeping what was typed, `CertificatesModule` getting both
defaults, and the drop-down switching the screen. `tst_DocumentLayout` (6): the
space drop-down and its two menus, all seven tree actions present and greyed on
a read-only space, Move down from the menu reordering the tree as the button
did, the attachments section folded when empty and open when not, the manual's
two buttons in the page toolbar reporting outwards, and a splitter position and
a dialog size surviving a restart through a throwaway settings file.

**File sizes** (CLAUDE.md Â§9). Six files were split, all along seams the round
itself created:

- `MainWindow.cpp` **365 â 321**: `VesselSelectorBar` (the fleet and which
  vessel is chosen) and `AttentionCounts` (one sweep of every provider, which
  both the counts and the line need). Over the guideline and **left there**:
  what remains is one builder whose two halves are the sections-and-pages stack
  and the header row, and separating those into a class would need five
  back-references to the window to say nothing new. Reported rather than
  contorted â it is smaller than it was.
- `DocumentsWidget.cpp` 330 â **288**: `DocumentSearchNavigation`, because the
  search box moved into the window header while what a result *means* stayed
  here.
- `DocumentTreePanel.cpp` 355 â **301**: `DocumentTreeMenu` (which actions
  exist and when they are offered) and `DocumentTreeRow` (what a page looks
  like in the tree â the same cut the certificates module made for its row
  rendering).
- `DocumentPageView.cpp` 312 â **287**: `DocumentPageEditor`, which is page 1
  of the stack it already had inside it.
- `DocumentAttachmentPanel.cpp` and `DocumentSpacePanel.cpp` both came back
  **under** 300 once their button rows became menus.

The others at the boundary are unchanged by this round or one line over it:
`DocumentHistoryDialog.cpp` 311, `DocumentAttachmentRepository.cpp` 310,
`DocumentPageRepository.cpp` 305, `DocumentAttachmentActions.cpp` 303.

**One thing to decide.** `DocumentWidgetState` â splitter positions and dialog
sizes in `QSettings` â is the same idea as `TableHeaderSettings`, and that
file's own comment says that when a second module wants it, it should move
somewhere shared rather than be copied. There is nowhere shared: `core/` must
stay usable without a window and links no widgets, and `app/` already links the
modules, so a module cannot link back. Making that shared home means a new
library and a line in CLAUDE.md Â§8's folder layout, which is the developer's
call â so for now it sits in the documents module, holds nothing
document-specific, and is ready to move.

**Verification.** Clean Debug and Release rebuilds from empty build
directories, 0 warnings, **73/73 suites and 947/947 cases** in each. `dist\`
redeployed with the exe copied first and `windeployqt` after it. The app was
not launched â the developer does the on-screen checks.


### Document Management, step 3b â the library â

`docs/document-library-spec.md`, in full. The biggest structural change this
module has had: a *library* of folders and documents replaces a flat list of
spaces, and a vessel's one space becomes a vessel library.

**Two storage decisions were left to this round. Both are reported here for
the developer to confirm or overrule.**

**1. The standard vessel folder structure lives in a table of its own,**
`document_standard_folder`, nested through `parent_id` like `document_folder`
beside it. The alternatives were hard-coding it in C++ or inserting it in
migration 016. Neither works: Â§5 has the office *editing* the structure, which
makes it data rather than code; and a migration must never be edited once it
has been applied (CLAUDE.md Â§6.6), so a structure written by 016 could never
be corrected without a second migration for every change.

So the table is created empty by the migration and **seeded from code into an
empty table only** â `DocumentStandardFolders::ensureSeeded()`, which the
module calls every time the Documents screen opens. Running it a second time
adds nothing, even after the office has renamed half of it. The default is
five folders in `kSeed`: Shipboard manuals and Drawings at the top, with
General, Hull and Engine under the first. **That is a guess, and the
developer's to replace** â it is five lines in one array and changing it is
safe, because the seed never touches a table that already has rows.

**2. A File document's versions live in `document_file_version`,** the twin of
`document_attachment_version` from step 3, and which version is *current* is
read back through a new `document_space_revision.file_version_id` rather than
written on the version row. Â§3 asked for the attachment file storage to be
reused rather than a second mechanism invented, and this is that: the same
immutable-row shape, the same 25 MB rule (`DocumentAttachmentLimits`, shared,
not copied), the same `DocumentAttachmentFiles` for Open and Save asâ¦

Pointing the revision at the version rather than flagging the version is what
keeps Â§6.7: "which revision is this file" has exactly one answer â the
revision that names it â so there is no stored status to go stale. It also
means Rev 1 still hands out the file Rev 1 was approved with, which is the
whole reason an approved plan is version-controlled at all.

What differs from an attachment: a version hangs off the *document* rather
than off a page, because a File document has no pages; and it carries the
office's free-text `label` â "Rev 3 â approved DNV 12 May 2024" â because what
a class society writes on an approved drawing is not this program's to format.

**`MigrationRunner` has a second mode, and it is tested as a mode.** Â§3.1 asks
for SQLite's documented procedure for altering a table other tables reference:
foreign keys **off before** the transaction (`PRAGMA foreign_keys` is ignored
*inside* one), `PRAGMA foreign_key_check` clean **before** commit, keys back on
afterwards. A migration asks for it with a marker line of its own:

```sql
-- MIGRATION-MODE: TABLE-REBUILD
```

Applying one migration came out of `MigrationRunner` into a new
`core/MigrationApplier` â the runner had reached 438 lines with the mode in it,
and the seam is a real one: the runner finds, orders and checksums the files,
and the applier runs one of them in whichever mode it asks for. Four new cases
in `tst_MigrationRunner`, including `plainModeCannotDropAReferencedTable`,
which is the proof the mode was needed rather than the assumption, and
`tableRebuildRefusesToCommitBrokenReferences`, which is Â§6's forced violation.

**Migration 016.** Creates `document_standard_folder` and `document_folder`,
rebuilds `document_space` (kind widened to MANUAL / COLLECTION / FILE, the
`vessel_id` UNIQUE constraint dropped, `folder_id` added), then creates
`document_file_version` and adds `document_space_revision.file_version_id`.
Its statements are ordered so that no table ever references a table that does
not exist at that moment, because `ALTER TABLE â¦ RENAME TO` re-parses the whole
schema and would fail on a dangling reference.

**Â§3.2's data move needs no rewriting, which is the point.** `folder_id` NULL
already means "at the top of its library", `vessel_id` already says which
library, and vessel spaces were already Collections â so company spaces land at
the top of the Company library and vessel spaces become Collections at the top
of their vessel's library by being *preserved*, not converted.
`tst_DocumentLibraryMigration` proves it on a database built from real 014/015
rows: a company Manual, a vessel Collection, two pages (one pending
withdrawal), a space revision, a page revision with `plain_text`, an FTS row,
an attachment with two versions, a revisionâattachment link and an image â all
of it still there and still linked, `foreign_key_check` clean, keys back on. It
also strips the marker line from the real 016 into a `QTemporaryDir` and proves
the migration then fails, so losing that line cannot pass silently.

**Â§4's permissions are in one place.** `DocumentLibraryScope` answers who may
see and change which library, and every repository in the module consults it â
rather than three repositories each carrying their own copy of the rule, which
is three chances to forget. CLAUDE.md Â§3 is explicit that the vessel filter
belongs in the repository layer and in one place: "a screen that forgets would
leak another vessel's data to a crew member."

**Â§5's screen is three columns.** The library tree on the left, what is
selected in the middle, attachments on the right.

- **The Library drop-down** (`DocumentLibrarySelector`) replaces the space
  drop-down: Company, then each vessel this installation may see â two entries
  on a vessel, because Â§4 says a vessel never learns another vessel's library
  exists.
- **One tree** (`DocumentLibraryTree`) of folders â documents â pages replaces
  `DocumentTreePanel` and the list half of `DocumentSpacePanel`, both deleted.
  Two panels could not have shown a manual inside a folder at all. Kinds are
  marked `[M]` / `[C]` / `[F]` for now: there are still no icon assets in
  `resources/`, the same cosmetic gap the module's own icon has.
- **The pages of one document at a time.** Folders and documents are always
  loaded; a document's pages load when it is the document being looked at.
  Loading every page of every document would be a revision query and an
  attachment query each, on every reload â and a reload happens after every
  edit.
- **The File document view** (`DocumentFileView`): the current version's name,
  size, label and date, its note, Open, Save asâ¦, Upload new versionâ¦,
  Publishâ¦ and History. Open and Save asâ¦ act on the version the view is
  *showing*, so nobody opens a published file while reading about an uploaded
  one.
- **Both side panels fold and are remembered.** The Attachments column folds by
  its own heading, as Â§2.3 already had it; the library column has a â of its
  own. A remembered fold wins, and Â§2.3's "folded when the page has no files"
  is what applies until the reader has ever folded it themselves â which is why
  that rule's existing test still passes unchanged.
- **Standard vessel foldersâ¦** (office, Company library) and **Apply standard
  folders** (office, a vessel library) are on the right-click menu. Apply adds
  missing folders only: it never moves, renames or restores one, and a folder
  the ship deleted stays deleted, which is what "missing only" has to mean
  where deletion is soft.

**Existing assertions that changed, and why.** All of them are consequences of
the spec, not of the implementation:

- `tst_DocumentSpaces` lost four cases about one-space-per-vessel
  (`vesselSpacesAreCreatedOncePerActiveVessel`,
  `runningTheSetupTwiceCreatesNoDuplicates`, `aVesselSpaceCannotBeDeleted`,
  and the `DocumentVesselSpaces` half of `aVesselMayEditItsOwnSpace`). Â§3.2
  removes that mechanism: a vessel has a library now, not one space, so
  "exactly one, undeletable" is no longer true and should not be asserted. What
  those cases were really protecting â an archived vessel vanishing without its
  rows being destroyed â is asserted instead as
  `anArchivedVesselsLibraryIsHiddenNotDeleted`, and two new cases cover the
  drop-down's contents and a vessel creating several documents of its own.
- `tst_DocumentLayout`'s `theSpaceDropDownListsEverySpaceAndSelectsOne` is
  gone with `DocumentSpacePanel`; the Library drop-down is covered in the new
  `tst_DocumentLibraryScreen`.
- `theTreeHasEveryActionTheButtonRowHad` and
  `theRightClickMenuMovesAPageLikeTheButtonsDid` became one case,
  `thePageMenuHasEveryActionTheButtonRowHad`, asked of `DocumentTreeMenu`
  directly. The menu is now built and connected for the length of one popup, so
  there is no panel holding wired-up actions for a test to trigger. That the
  items do the work is covered where the work is â `tst_DocumentTree` for
  moving and deleting pages â and what the case was ever really about, which
  actions exist and which are greyed on a read-only library, is unchanged.
- `DocumentPageView` no longer takes an attachments repository: Â§5 moved that
  list into a column of its own, so every construction of it in the tests lost
  an argument.
- `DocumentSpaceRepository::createCompanySpace()` is gone. Creating a document
  is `DocumentSpaceWrites::create(vesselId, folderId, name, kind, â¦)`, because
  a document now goes somewhere. The test fixture gained `addDocument()` and
  `addDocumentIn()` for it, and two suites that used to create a company space
  and then claim it for a vessel with a hand-written `UPDATE` now simply create
  it in that vessel's library.
- Nothing else changed. The other 70 suites pass untouched.

**New suites** (Â§6). `tst_DocumentLibraryFolders` (8): nested folders, moving
one, the move under its own descendant that must be refused, delete only when
empty and with a reason otherwise, Company folders refused on a vessel, each
kind of document created in a folder, a document moved between folders, and two
manuals in one folder keeping separate revision numbering.
`tst_DocumentStandardFolders` (5): the seed into an empty table only, a new
vessel library getting the structure, Apply adding only what is missing and
nothing the second time, Apply never moving, renaming or restoring, and the
office-only rule â including that a vessel may still apply the structure to its
own library but not to anybody else's. `tst_DocumentFileDocuments` (7): upload â
pending, publish â current with its revision number, older versions kept and
listed with their revisions, publishing refused when nothing is pending, the
25 MB limit refused before anything is stored, Open and Save asâ¦ handing out
the stored bytes, and a read-only library refusing both upload and publish.
`tst_DocumentLibraryScreen` (6): the Library drop-down, the tree's three
levels and its breadcrumb, one document's pages loaded at a time, the menu
offering what applies and greying what Â§4 forbids, the File view showing the
current version, and both side panels folding and coming back folded through a
throwaway settings file. `tst_DocumentLibraryMigration` (7) and
`tst_MigrationRunner`'s four new cases are described above.

**File sizes** (CLAUDE.md Â§9). Everything this round added is split and inside
the guideline. The splits, each along a seam the round itself created:

- `MigrationRunner.cpp` would have been 438 â **237**, with
  `MigrationApplier.cpp` (228) beside it.
- `DocumentFolderRepository.cpp` 527 â **295**, with `DocumentFolderMoves`
  (140) and `DocumentFolderRemovals` (102).
- `DocumentStandardFolders.cpp` 416 â **273**, with
  `DocumentStandardFolderApplier` (192).
- `DocumentSpaceRepository.cpp` 380 â **207**, with `DocumentSpaceWrites`
  (198) â reads on one side, writes on the other.
- `DocumentLibraryTree.cpp` 561 â **254**, with `DocumentLibraryTreeMenus`
  (190), `DocumentLibraryTreeBuilder` (228) and `DocumentLibraryTrail` (96).
- `DocumentLibraryActions.cpp` 315 â **273**, with `DocumentMoveTargetDialog`.
- `DocumentsWidget.cpp` 288 â **252**, with `DocumentDetailPresenter` (134:
  what is selected and what the two right-hand columns therefore show) and
  `DocumentDetailView` (84: the switch between a page, a file and a folder).
- `DocumentAttachmentPanel.cpp` reached 307 when it gained the remembered
  fold, and came back to **241** with `DocumentAttachmentRow` (105) â the same
  cut `DocumentTreeRow` is.

`DocumentPageView.cpp` is **277**, down from 287, having lost the attachments
list. The module's largest production file is still
`DocumentAttachmentRepository.cpp` at 310, unchanged by this round.

**Verification.** Clean Debug and Release rebuilds from empty build
directories, 0 warnings, **78/78 suites and 990/990 cases** in each. `dist\`
redeployed with the exe copied first and `windeployqt` after it. The app was
not launched â the developer does the on-screen checks.

### Documents â making the library usable without knowing where to click â

`docs/documents-discoverability-spec.md`, in full. From the developer's first
real use of step 3b's library: everything worked, and almost nothing could be
**found**. Three documents were created in the wrong place, one menu item
could not be found a second time, the attachments column had vanished, and a
manual with sections said it had none.

**The rule the round was built on (Â§2): every action is reachable from a
visible button. Right-click stays, as a shortcut to the same actions â never
the only way.** That is why almost nothing here is a new capability. The
actions existed; what was missing was a way to see them.

**The two bugs Â§1 records were proved before they were fixed**, which Â§8 asked
for explicitly. Run against the code as it stood:

```
FAIL!  : aManualWithSectionsDoesNotSayItHasNone()
         (a manual with a section said: This document has no pages yet.)
FAIL!  : aFoldedAttachmentsPanelCanBeReopened()
         'fold->isVisibleTo(&screen)' returned FALSE
```

**What caused "This document has no pages yet" on a manual that had pages.**
Not the message, which was correct for what the screen thought it was
showing. `DocumentDetailPresenter` had one path for a page and no path for a
*document*, so selecting the manual itself fell into the page path with no
page â and that path says the document is empty.

Underneath it was something worse, and it is the reason the fix is in
`DocumentLibraryTree::reload()` rather than only in the presenter.
**Which document is open was being decided by a signal that the rebuild
blocks.** Opening a document loads its pages, which rebuilds the tree; the
rebuild selects a row itself with the tree's signals blocked, so
`currentItemChanged` never fires for it; and on a first load there was no
earlier selection to follow. The tree could therefore be *showing* a manual
while `m_documentId` was still empty, and `currentDocument()` â which the
presenter, the menus and the toolbar all ask â answered with nothing. Now
`reload()` reads the restored selection and follows it, taking one extra pass
at most: the second loads that document's pages, the same row comes back, and
the two agree.

**What caused the vanished attachments.**
`m_attachments->setVisible(node.isPage())` â the whole column was hidden
whenever anything but a page was selected, and a folded column has nothing
left to click. Â§6's answer is that folding is a
**state**: the column always leaves a labelled strip, and when attachments do
not apply the strip says why rather than disappearing ("A File document is
the file itself").

**Â§3, the toolbar.** `[ New â¾ ] [ â¯ ]` under the Library drop-down, always
visible, in `DocumentLibraryToolbar` (196). Every New item names its target:
"New folder in 'Office'", "New Manual in 'Office'â¦", "New section in 'Deck
Manual'", "New subsection under '2.1 Mooring'". The target rules are a pure
function in `DocumentLibraryTargets` (59) with no widgets in it, so the
right-click menu follows exactly the same rules as the toolbar â one answer
to "where will this land", not two. Where the library is read-only (the
company library on a vessel) the write items are greyed with a tooltip
saying so; Reset layout never is.

Every button, every middle-column action and every right-click item goes
through the same `DocumentLibraryTree` â `DocumentLibraryTreeMenus` â
`DocumentLibraryActions` path. **Three ways in, one implementation** â a
second copy of "create a folder" is how two routes drift apart.

**Â§4, words and icons.** `DocumentWords` (86, in `domain/`) is the single
source for what a child is called: a Manual's children are **sections** and a
Collection's are **pages**, everywhere â menus, buttons, confirmations, error
messages. It holds the plurals and the counts too ("1 section", "3 sections",
spelled out, because `%n` renders "(s)" without a translation file). The text
markers `[M]` `[C]` `[F]` are gone: `DocumentKindIcons` (125) gives a folder
`SP_DirIcon`, a File document `SP_FileIcon`, and draws the manual and the
collection with `QPainter` â no new image dependency â with a tooltip saying
the kind and the revision ("Manual Â· Rev 4").

**Â§5, the middle column.** `DocumentOverviewView` (260) replaces a one-line
label. A folder shows its path, what is in it with kind and revision, and
**New folder here** / **New document here â¾**. A document shows its kind,
revision and date and its **table of contents**, clickable, with **New
section** / **New page** and, for a Manual, **Publish revisionâ¦** and
**Revisionsâ¦**. An empty document says so in its own words ("This manual has
no sections yet.") with the next step beside the message. An empty library
says "This library is empty." with the two buttons that fix it.

**Â§6, the side panels.** `DocumentColumnLayout` (89) owns the three columns.
`setCollapsible(false)` on each, so a drag cannot delete a column, plus an
explicit fold when one is dragged shut. Worth recording **why that test
failed on the first attempt**: a column cannot be dragged to zero, because
the handle stops at the column's own minimum â a drop-down and a toolbar
wide, far more than the 24 pixels the first version looked for. So "dragged
shut" is read as "sitting on its own floor", which is safe because the only
thing that calls it is a handle being dragged; a window being resized never
reaches it. Both strips carry their label and the attachments strip always
carries the count. An **Attachments (2)** toggle sits above the page as well,
and the two controls move together. **â¯ â Reset layout** restores the default
widths, unfolds both and forgets the remembered fold.

**Â§7, the status bar.** `BackupStatusLine` (59) replaces four lines in
`main()` that could not be tested. The line now gives the reason â "no backup
folder has been chosen", "the backup folder D:\â¦ is not available", or the
first line of whatever went wrong â and carries a link; `StartupNoticeBar`
(39) renders it as rich text and `MainWindow::showDatabaseBackupSettings()`
switches to Settings and scrolls the Database backup section into view. A
successful backup still says where, with no link; today's backup still says
nothing at all, because a line every morning about something that worked is a
line people stop reading.

**Â§7's other half: the backup before a database update**, promised after
3b's table rebuild. `PreMigrationBackup` (131) writes
`ship-management.before-migration-<NNN>-<yyyy-MM-dd_HHmmss>.db` through the
existing `DatabaseBackup` â `VACUUM INTO` plus `PRAGMA integrity_check`, the
same checked write the daily backup uses, never a file copy â and keeps the
newest five, deleting only names it recognises as its own.
`MigrationRunner::setBackupFolder()` makes it run before the first pending
migration, and **if the copy cannot be made the migration does not start**:
the runner fails with a message saying the data has not been changed. A
brand-new database gets no copy, and neither does a start with nothing to
apply.

That last rule is the one worth defending. A migration that fails halfway
through a table rebuild is the single failure this program cannot talk its
way out of, so a copy that fails is not a warning to log past.

**Files and the Â§9 limit.** Eleven new files, all small; the ones that grew
were cut rather than allowed to run on:

- `DocumentPageView.cpp` 277 â **278**, having given the draft bar to
  `DocumentDraftBar` (55) and gained the attachments toggle.
- `DocumentDetailView.cpp` **84**, now a three-way stack (page, file,
  overview) with the folder label gone to `DocumentOverviewView`.
- `DocumentDetailPresenter.cpp` 134 â **234** â the document path, the
  contents lists and the attachment reasons are all new work.
- `DocumentLibraryTree.cpp` reached **320** with Â§3's actions in it, which is
  twenty lines over the guideline, so it was split along the seam Â§9 itself
  names: `DocumentLibraryTreeActions` (81) now holds the ten actions and the
  `carryOut()` they all end with, and the tree is back to **266** â it keeps
  the selection, the reload and what is on screen, and hands its two signals
  on so nothing outside has to know where the actions live. The toolbar, the
  middle column and the right-click menu all connect to that one class.
- `DocumentLibraryPanel.cpp` **136**, `DocumentLibraryTreeMenus.cpp`
  **229**, `DocumentLibraryTreeBuilder.cpp` **260**,
  `DocumentAttachmentPanel.cpp` **278**, `DocumentsWidget.cpp` **287**,
  `MigrationRunner.cpp` **299** â all inside it.
- `MainWindow.cpp` 321 â **332** is the one file this round left over the
  guideline, and it is reported rather than hidden. It grew by eleven lines;
  extracting `StartupNoticeBar` is what kept the growth to eleven, and
  splitting the shell window is a round of its own. For context it is well
  inside the spread of what was already there â `VesselRepository.cpp` is
  430, `CertificateListWidget.cpp` 416 â but that is a reason to say so, not
  a reason to ignore it.

**Tests.** Three new suites, 31 cases: `tst_DocumentDiscoverability` (13,
Â§3âÂ§6 at the widget level), `tst_PreMigrationBackup` (9) and
`tst_StartupNotice` (9). Everything they touch is a `QTemporaryDir` â their
own database file, their own migrations folder, their own backup folder and
`DocumentWidgetState`/`BackupSettings` settings overrides â so no test can
reach the real data folder or the real settings (CLAUDE.md Â§10.1).

Two of those cases are the Â§1 bugs quoted above. **Three more production
faults were found by tests that failed first**, which is the argument for
writing them that way:

1. **`DocumentLibraryTree::select()` used freed memory.** It selected the row
   and then scrolled to it â but selecting a document opens it, which rebuilds
   the tree and deletes that very item, so the scroll read the item after it
   was gone. It crashed the suite in a backtrace through
   `QTreeWidget::scrollToItem`. Â§5's clickable table of contents is a caller,
   so this would have crashed the app the first time the developer clicked a
   section there. Scrolling now happens first, and `setCurrentItem` scrolls
   to what it selects anyway.
2. **The splitter floor**, described under Â§6 above: a column cannot be
   dragged to zero, so looking for 24 pixels meant the fold never fired.
3. **The first version of the `reload()` fix went too far** and followed the
   restored selection even when a caller had just said which document to
   open, which broke `selectPage()` â a search result in another document.
   `tst_DocumentLibraryScreen`, an existing suite, caught it. The follow now
   applies only when nothing is open yet, which is the case it was written
   for.

Two more were test-only faults worth remembering, because both have bitten
this project before. **A widget added to another widget's layout becomes its
child and is deleted by it**, so a stack-allocated view in a layout is
deleted twice â and `DocumentColumnLayout` parents itself to its splitter,
which is the same trap one level up. And **every `QTreeWidgetItem*` taken
before a reload is dangling afterwards**: opening a document rebuilds the
tree, so the test reads the row again instead of reusing the pointer.

**Verification.** Clean Debug and Release rebuilds from empty build
directories, 0 warnings, **81/81 suites and 1021/1021 cases** in each.
`dist\` redeployed with the exe copied first and `windeployqt` after it. The
app was not launched â the developer does the on-screen checks.

### Document Management, step 4 â the document control register â

`docs/document-control-register-spec.md`, in full. The spec replaced the old
step 4 (links and templates) because ISM Code Â§11.2 asks for something the
module did not yet have: valid documents at every relevant location, changes
approved by authorised people, obsolete documents promptly removed. Steps 1
to 3c built the writing, revising and history; this step adds what a
controlled document is *about* â its number, its owner, which vessels it
applies to, when a revision takes effect, when it is due for review, and
whether it has been withdrawn from use.

**Two migrations, both additive.** 017 adds `lookup_item` and
`vessel.vessel_type_id`; 018 adds seven columns to `document_space`, two to
each revision table, and the `document_applies_to` and `document_review`
tables. Every statement is an `ADD COLUMN` or a `CREATE`, so `document_space`
is not rebuilt â 016 had to rebuild it and said why at length; a migration
that touches less can break less.

That claim is what `tst_DocumentControlMigration` exists to check, against a
database stopped at version 16 with a vessel, a Manual, a Collection, a File
document, a whole-manual revision, a page revision and a file version in it.
Every row survives; every existing document gets `first_revision_number = 1`
and keeps its published numbers; `applies_to` reads `ALL`; the revision line
columns are NULL; `vessel_type_id` is NULL; `PRAGMA foreign_key_check` comes
back empty and enforcement is back on. An additive migration can still fail
that last one â a new `REFERENCES` clause is checked against the rows already
there â which is why Â§9 asked for it by name.

**Rev 0.** A document created from this step on numbers its first revision 0,
because that is what a maritime office means by a first issue. The number
comes from a new `first_revision_number` column, defaulting to 1, so no
document that already has history is renumbered. Â§6 asked for every place
where a revision number of 0 had been read as "no revision" to be found and
fixed, and the two display faults left after the first pass were **proved
first**, as Â§9 required:

```
FAIL!  : theTreeTooltipSaysRevZero()
         Compared values are not the same
           Actual   (DocumentKindIcons::tooltipFor(SpaceKind::Manual, 0)): "Manual"
           Expected (QStringLiteral("Manual Â· Rev 0"))                   : "Manual Â· Rev 0"
FAIL!  : theOverviewSubtitleSaysRevZero()
         'subtitle().contains("Rev 0")' returned FALSE
```

Both were the same shape of mistake: a plain `int` used as both a number and
a "there isn't one". They are `std::optional<int>` now, in
`DocumentKindIcons::tooltipFor`, `DocumentLibraryTree::documentRevision`,
`DocumentOverviewEntry::revision` and `DocumentHistoryReader`'s manual
number â so "Rev 0" and "nothing published yet" are two different values
rather than the same one read two ways.

**The revision line.** Every publish now carries a change type and an
effective date, and is refused without them **in the service** rather than
only greyed in a dialog. Â§8 asked for that, and it matters because there are
three publish paths â a Collection page, a whole manual, a File document â
and a check in each dialog is three checks, one of which a later screen
forgets. `revisionControlRefusal()` is a domain function; all three
publishers ask it. The line itself â `Rev 3 Â· Content Â· effective 15 Mar
2027`, or `takes effect` while the day has not come â is composed in one
place (`DocumentRevisionLine`) and handed to the page header, the overview
and the file view as a finished string, so they cannot word it differently.

**Three defects this round's tests found in this round's own code**, each
fixed and each with the test that caught it:

1. `DocumentHistoryReader::listPageHistory` did not read `change_type_id` or
   `effective_date`. The columns had been added to the publisher and to the
   space-revision read, and the page-history query went on selecting what it
   had always selected â so a revision knew when it took effect in the
   register and did not in History, from the same database. The columns are
   now in `DocumentRevisionRows`, one place for every revision read, which is
   the shape of fix that stops it happening again.
2. `DocumentSpaceRepository::mayEdit(const DocumentSpace&)` asked the library
   scope and not the archive mark, so an archived document could still be
   edited and published through the page repository. Â§3.5 says an archived
   document is read-only; now both routes to that question agree, and the
   screens read the same answer to decide whether to offer editing at all.
3. The register's Effective and Next review columns formatted their dates
   through `QLocale`, which on this machine rendered "15 ÑÑÑ 2026" beside an
   overview saying "effective 15 Jan 2026". The rest of the application uses
   `QDate::toString("dd MMM yyyy")`; the register does now too.

**Status, superseded and archive.** Status is computed â Draft, Published,
Archived â except Archived, which is an act somebody performed and therefore
stored (`CLAUDE.md` Â§6.7). Every older revision is marked "Superseded by
Rev N Â· date" in History, in the Record of Revisions and in a File document's
History; opening one shows a red bar; and a copy of an old file version is
named `ga-SUPERSEDED.pdf` rather than `ga.pdf`, because once the file is off
this machine the program has no further say in how it is read. Archiving asks
for a reason and refuses an empty one â "archived, no reason given" is the
line an auditor asks about. An archived document is hidden from the tree
unless **Show archived** is ticked, greyed and marked when it is shown, and
keeps every revision it ever had.

**Review.** Next due is the later of (the latest revision's effective date,
the latest recorded review) plus the interval, computed at the moment of
display. Amber within 30 days, red once the day has passed, on the overview
and in the register. **Record reviewâ¦** stores a review that found no change
needed; one that finds a change is simply a new revision, so there is nothing
to record for it. The module now has an `AlertProvider` for the first time â
the sidebar badge and the daily banner count documents whose review is
overdue or due within 30 days.

Â§3.6 asked whether a count belonging to no vessel could be expressed without
changing `app/`. **It can, and nothing in `app/` was changed.** An empty
vessel id is already this module's word for the Company library everywhere
else, `AttentionCounts::sweep` passes it through, `AlertBanner` shows the
name it is given, and `MainWindow::showAttentionFor` treats an unknown or
empty vessel id as "do not change the selection" while still switching to
Documents. The reasoning is recorded in `DocumentReviewAlertProvider.h` so
the next reader does not have to work it out again.

**The register** is a table model over one repository read â one query for
the revisions, not one per document, because a company's whole document set
is the screen most likely to be opened on a slow machine. Ten columns,
sortable by any of them (every cell answers a sort role with a value that
sorts properly, so "Rev 10" does not come before "Rev 2"), a filter row for
Kind, Owner, Status, Review due and a text box over number and title, and
**Export CSVâ¦** which writes what the table is *showing* â the filter
included, because a register narrowed down to one department is the list
somebody meant to hand over.

**Applies to** is stored and shown but decides nothing yet; using it is step
7. The case worth knowing is a vessel whose type nobody has filled in: it
matches "All" and "named by name", and **no type at all** â not even a
mistaken tick of every type there is. A ship quietly told that a chemical
tanker manual applied to it, on the strength of an incomplete record, is the
failure that rule exists to prevent.

**Three editable lists** in one `lookup_item` table: vessel types in
Settings, owner departments and change types in **Documents: â¯ â Listsâ¦**.
Why they are in two places is `CLAUDE.md` Â§7 â adding to a module must not
require changes in the shell â and the vessel type is core's because the
vessel record is. The five buttons are the same for all three, and
`core/LookupListEditor.h` is header-only with no `Q_OBJECT` so that both UI
layers can compile their own copy: `ShipCore` is the only library both link,
and it links `Qt6::Core` and `Qt6::Sql` rather than `Qt6::Widgets`. Defaults
are seeded into an **empty list only** â a list that has ever had a row,
retired ones counted, is left exactly as it is, so the office's edits are
never undone by a later start-up. Retiring is not deleting: the entry stays
on everything that already names it. All of it is office only, refused in the
repository rather than by greying a button.

**Shared code outside the module**, listed in `docs/roadmap-and-pending.md`
for the Certificates chat: `core/LookupItemRepository`,
`core/LookupListEditor.h`, `core/LookupListDefaults.h`,
`vessel.vessel_type_id` with `Vessel::vesselTypeId`, a **Vessel type** field
on `VesselEditForm`, and a **Vessel types** section in Settings. The vessel
form takes its choices as plain data rather than a repository, so the eleven
existing cases that build a form with no database at all still compile â and
so that a form, which is UI, holds no SQL.

**Verification.** Clean Debug and Release rebuilds from empty build
directories, 0 warnings, **90/90 suites and 1146/1146 cases** in each.
`dist\` redeployed with the exe copied first and `windeployqt --release`
after it. The app was not launched â the developer does the on-screen checks.

**Files over the ~300-line guideline (`CLAUDE.md` Â§9).** One grew in this
round: `VesselRepository.cpp`, 430 â **435**, which is one column's worth of
read, insert and update, and Â§8 of the spec asked for it not to grow further
than it had to. `DocumentHistoryReader.cpp` reached 313 while the revision
line was added and was split back to **267** by moving the row mapping into
`DocumentRevisionRows` â the helper that fixes defect 1 above. Nothing else
this round touched is over: `DocumentsWidget.cpp` 298 (split once, by moving
the attachment wiring into `DocumentAttachmentWiring`),
`DocumentLibraryToolbar.cpp` 258 (`DocumentControlToolbarItems`),
`DocumentHistoryDialog.cpp` 294 (`DocumentHistoryComparisons`),
`DocumentSearchQuery.cpp` 266 (`DocumentSearchTerms` and
`DocumentNumberSearch`). Still over from earlier rounds and untouched here:
`ManagedFileStore.cpp` 424, `CertificateListWidget.cpp` 416,
`CertificateRepository.cpp` 413, `EndorsementRepository.cpp` 401,
`VesselAttachmentRoots.cpp` 342, `MainWindow.cpp` 332,
`CertificateCsvImporter.cpp` 311, `DocumentAttachmentRepository.cpp` 310,
`DocumentPageRepository.cpp` 305, `DocumentAttachmentActions.cpp` 303,
`CertificateCsvFormat.cpp` 302. Test files run longer by the house habit; the
largest written this round is `tst_DocumentRegister.cpp` at 546.

**Assertions changed in existing suites, with reasons.** All in
`tst_DocumentHistoryUi`, all because Â§3.4 added a **Status** column to the
page-history table and the Record of Revisions tree: the header lists now
include it, and the note moved from column 4 to 5 in the table and from 2 to
3 in the tree. One assertion was added there rather than changed â that row 1
reads "Superseded by Rev 1". Several view and presenter call sites in
`tst_DocumentLayout`, `tst_DocumentUnpublishedChanges`,
`tst_DocumentDiscoverability` and `tst_DocumentLibraryScreen` were updated
for signatures that now take a prepared revision line, which is a change of
arguments and not of what is asserted.

### Document Management, step 4 follow-ups â five things the developer saw â

`docs/step4-followups-spec.md`, in full and in the order it gives. Nothing
here is new function: it is the round after an on-screen check, and every
part of it is something that was wrong to look at or awkward to use.

**Â§1 A shared UI library.** Step 4 had to put `LookupListEditor` â a
261-line widget â into `core/` as a header-only file, because core does not
link Qt Widgets and there was nowhere else both the shell and a module could
reach. There is now: `src/widgets/`, built as **`ShipWidgets`**, which links
`ShipCore` and `Qt6::Widgets` and nothing else. `ShipApp` and
`ShipDocuments` link it; `ShipCertificates` may when it wants to. The editor
moved there as an ordinary `.h`/`.cpp` pair with `Q_OBJECT`, and `core/`
keeps `LookupItem`, `LookupItemRepository` and `LookupListDefaults`.
`CLAUDE.md` Â§8 lists the folder and Â§5 says where the screen for a lookup
list lives. A module still never includes another **module's** headers;
`src/widgets/` is shared ground like `core/`, and `tst_CoreHasNoWidgets`
now reads every file under `src/core/` and fails on a `QtWidgets` include,
so the reason the editor had to move cannot come back unnoticed.

**Â§2 The window must fit the screen â the cause was exactly the one the
spec guessed.** Save and Cancel below the bottom of the screen with the
window maximised, and the window's height unchangeable. `tst_WindowFits`
was written first and failed first, which is what the round was asked for:

```
FAIL!  : TestWindowFits::theWindowFitsASmallScreen()
         the window cannot be made shorter than 887 px
FAIL!  : TestWindowFits::noStackedPageInsistsOnMoreThanTheWindowMay()
         Settings: 826 px
```

A `QStackedWidget`'s minimum height is the **largest** minimum of its pages,
so one tall page sets the floor for the whole window whatever is on screen.
Settings was that page: step 4 gave it a fourth section and it laid out in
one column. So Â§3's tabs are also Â§2's fix, and the two rules are under test
from now on â the main window's minimum height is **â¤ 700 px** whatever
module is shown, and no stacked page insists on more than 600.

**Â§3 Settings in tabs.** One `QTabWidget` â Alerts, Attachment folders,
Vessel types, Database backup â each tab its own page **inside a
`QScrollArea`**, so a section is never squeezed to the point where its
buttons are half a button. The Alerts thresholds moved out into
`app/AlertThresholdSettings` and kept their own Save, and gained the
Discard changes the spec asked for; the other three save as they always
did. The last tab used is remembered (through an overridable settings file,
so no test touches the real one), and the status-bar backup link opens the
Database backup tab directly. `SettingsPage.cpp` came down from 243 lines to
152 as a result: it is a tab host now and nothing else.

**Â§4 Save and Cancel at the top.** In edit mode the header row shows Save
and Cancel where Edit was, Confluence-style, with Ctrl+S and Esc; History,
Publishâ¦ and Revisionsâ¦ are hidden while editing, because you publish what
you have saved. The bottom row is gone â the editor has no `QPushButton`
children at all now, which is how the test says so. Esc and Cancel ask
before throwing away typed text, and the question is asked by comparing the
editor against what it opened on rather than from a flag, so typing
something and undoing it back counts as no change. `DocumentPageEditor` was
searched for siblings: it was the only in-place editor with a bottom Save
row; the three dialogs use `QDialogButtonBox`, which Â§4 does not mean.
The header row became `DocumentPageToolbar` when `DocumentPageView.cpp`
reached 358 lines (`CLAUDE.md` Â§9); the view is 225 now.

**Â§5 A new Manual starts with something to write in.** New Manual â New
section â Edit was three steps before typing a word. Creating a Manual now
writes its first section, **"1 General"**; a Collection gets **"New page"**;
a File document is unchanged, because it *is* the file. Both are ordinary
draft sections â renamed by typing over the title, deleted like any other.
The rule lives in `DocumentCreation`, in the **service** layer, because all
three ways in (the right-click menu, the New â¾ button, the middle column's
"New document here") reach one implementation, and because the document and
its first section land in one transaction: a manual whose row exists and
whose section does not is not something anybody could fix from the screen.
After creating, the tree selects the new section and it opens in edit mode
**with the title selected**. That last part is a *record-then-flush*: the
menus learn the new id before the tree rebuilds, so the row does not exist
yet when the id is known â the tree remembers the pair and flushes it at the
end of `reload()`, clearing it **before** selecting, because `selectPage()`
can itself reload and would otherwise flush for ever. New section and New
page from the toolbar and the menu open the same way. The "this Manual has
no sections yet" message from 3c stays, and is tested, for a manual whose
sections have all been deleted.

**Â§6 The attention line counted documents as certificates.** It did, and the
line still produces the old sentence when it is handed no words, which is
how the bug is kept under test rather than only described:

```
"â  94 certificates need attention Â· 1 vessel"   â 93 certificates and one
                                                   document review
"â  93 certificates Â· 1 document review need attention Â· 1 vessel"
```

`AlertProvider` gained `itemNoun(int)` â pure virtual, so a provider cannot
report a count without saying what it counted. `AttentionCounts::sweep()`
collects one phrase per provider, and the line joins them. "Â· N vessels"
counts vessels only: the Company library reports under an empty vessel id,
and a company-wide document is not a ship with something outstanding, so a
company review on its own leaves the vessel half off rather than saying
"0 vessels". The panel lists the Company library as its own row, named
"Company library" rather than the drop-down's bare "Company", which reads
as a ship's name in a list of ships. Its View button opens Documents â
Register narrowed to **Review due or overdue**, by moving the register's own
filter drop-down rather than the proxy behind it, so the reader can see what
narrowed the table and widen it again. The one `qobject_cast` per module
that decides what View shows moved out of `MainWindow` into
`app/AttentionNavigation`, which is where the next module's line will go.

**Verification.** Clean Debug and Release rebuilds from empty build
directories, 0 warnings, **96/96 suites and 1185/1185 cases** in each.
`dist\` redeployed with the app closed: the exe copied first, then
`windeployqt --release`. The app was not launched â the developer does the
on-screen checks, and Â§2 to Â§5 are all things only a pair of eyes can
confirm.

**Correction (7 Dec 2026), and a standing rule that came out of it.** The
sentence above was written of two folders that no longer existed. The clean
Debug and Release builds behind it were run in throwaway `build-clean\` and
`build-release-clean\` directories, `dist\` was deployed from the latter, and
both were then deleted so `git status` would be clean. The numbers were real,
but nothing was left to check them against: `build-release\` still held 6 Dec
files and was missing `tst_WindowFits.exe`, `tst_SettingsTabs.exe` and
`tst_CoreHasNoWidgets.exe`, and the deployed exe matched neither surviving
folder. Work that cannot be verified is indistinguishable from work that was
not done, and building elsewhere also broke this document's own convention
that `build-release\` *is* the Release directory.

Redone the same day in the two proper folders, both emptied first: `build\`
(Debug) and `build-release\` (Release), 0 warnings, **96/96 suites and
1185/1185 cases** in each, all 96 test executables present in both, and
`dist\` deployed from `build-release\` with the app closed and the paths read
back first. The exe that had been in `dist\` differed from the rebuilt one in
**5 bytes out of 3,679,446** â the PE `TimeDateStamp` at file offset 136â139
and the PE `CheckSum` at 216â219, which is derived from it â so it had been
compiled from exactly this source after all; only the stamp the linker writes
on each run differed.

SHA-256, both now identical because `windeployqt` adds DLLs beside the exe
without rewriting it:

```
build-release\ShipManagement.exe        fdf36c0201e5d54c7c11f9fbff3e8731376d104eb49be27fab9fc85116bfaa4b
dist\ShipManagement\ShipManagement.exe  fdf36c0201e5d54c7c11f9fbff3e8731376d104eb49be27fab9fc85116bfaa4b
```

The developer's instruction, from here on: builds happen **only** in `build\`
(Debug) and `build-release\` (Release); never build in another folder and
never delete a build folder after use; `dist\` is always deployed from
`build-release\`; and a report states which folders were used and the SHA-256
of `build-release\ShipManagement.exe` and
`dist\ShipManagement\ShipManagement.exe`.
It is now a project rule, written up as `CLAUDE.md` Â§10.2 "Builds and
deployment".

**Files over the ~300-line guideline (`CLAUDE.md` Â§9).** Two grew past it in
this round and are named rather than hidden:
`DocumentsWidget.cpp` 298 â **318** (Â§5's one connection and Â§6's
`showReviewsDue()`) and `DocumentLibraryTree.cpp` 277 â **315** (Â§5's
pending-open). Both additions are wiring rather than rules, and both files
are already split along every layer seam they have, so the next split is of
the wiring itself â a `DocumentsWidgetWiring`, and either a pending-open
helper or moving that flow up into the screen. That is recorded in
`docs/roadmap-and-pending.md` rather than done here, because this spec asked
for five fixes and a sixth refactor of two busy screens would have been a
sixth change nobody asked to review. Two files came **down**:
`SettingsPage.cpp` 243 â 152 and `DocumentPageView.cpp` 270 â 225, both by
moving a piece into a new class beside them.
`MainWindow.cpp` was touched and came out the same 332. Still over from
earlier rounds and untouched here: `VesselRepository.cpp` 435,
`ManagedFileStore.cpp` 424, `CertificateListWidget.cpp` 416,
`CertificateRepository.cpp` 413, `EndorsementRepository.cpp` 401,
`VesselAttachmentRoots.cpp` 342, `CertificateCsvImporter.cpp` 311,
`DocumentAttachmentRepository.cpp` 310, `DocumentPageRepository.cpp` 305,
`DocumentAttachmentActions.cpp` 303, `CertificateCsvFormat.cpp` 302. Test
files run longer by the house habit; the two written this round are
`tst_DocumentFirstSection.cpp` 351 and `tst_DocumentAttentionLine.cpp` 336.

**Assertions changed in existing suites, with reasons.** One:
`tst_DocumentReview::theAlertProviderReportsCompanyDocumentsUnderCompany()`
expected the Company library's alert row to be named "Company" and now
expects "Company library", which is Â§6's wording. The Library drop-down
still says "Company" â that is `DocumentLibraryScope`'s word and it did not
change. Five documents suites and `tst_DocumentArchive` were updated for
`DocumentLibraryTree`'s new `DocumentCreation&` argument, which is a change
of arguments and not of what is asserted.

**New suites.** `tst_CoreHasNoWidgets` (Â§1), `tst_WindowFits` (Â§2),
`tst_SettingsTabs` (Â§3), `tst_DocumentEditHeader` (Â§4),
`tst_DocumentFirstSection` (Â§5), `tst_DocumentAttentionLine` (Â§6).

### Documents step 5 â editor and library redesign (8 Dec 2026)

Spec `docs/documents-editor-redesign-spec.md`, committed on its own first
(`6c26b93`) so the specification and its implementation are separate commits.
No migration: every change in this step is in the UI and in one core table's
accessors, so nothing about the schema moved.

**Â§9.2 first, as a failing test.** The developer's own sequence â type in a
section, click another section without pressing Save, come back â was written
as `tst_DocumentAutosave::typingThenClickingAnotherSectionKeepsTheChange()`
and run against the editor as it was. It failed, and so did the case beside
it:

```
FAIL!  : typingThenClickingAnotherSectionKeepsTheChange()
         (leaving a section without pressing Save must keep the change)
FAIL!  : leavingForAnotherDocumentKeepsTheChange()
         (leaving the page for anything else must keep the change)
```

The cause was not a missing Save: `DocumentPageView::showPage()` threw the
editor's contents away whenever it was told to show a different page, and the
save, when it did happen, took its page id from the presenter â which by then
had already selected the *other* section. So the fix is two things, not one:
a draft that writes itself, and **a save that carries the page it belongs
to**. Every autosave case now runs through the same wiring the screen uses
(`DocumentsWidget::saveDraftFor`), so a pass means the real screen keeps the
text rather than that a signal fired.

**Â§2, no edit mode.** A page this installation may change opens in the editor;
a page it may not opens in the reading view, which is a read-only
`DocumentRichEdit` so pictures, tables and boxes render exactly as they do
while being written. `DocumentAutosave` (service layer, because *when to save*
is a decision and not a widget's business) writes three seconds after the last
change, and at once on Ctrl+S, the Save button, leaving the page, Publish,
being taken off screen and the destructor. A failed save keeps the text and
asks Keep editing / Discard these changes before letting the page go; Keep
editing asks the screen to select that page again. The Edit / Save / Cancel
mode and `DocumentDraftBar` are gone.

**Â§3, the toolbar.** Six groups of icons with tooltips naming their shortcuts,
in a new shared `IconToolbar` (`src/widgets/`, per Â§11 â the next module will
not write it again) that folds what does not fit into a `Â»` menu rather than
clipping it. The four table buttons that used to sit there permanently are
retired: `DocumentTableTools` shows a contextual table bar only when the
cursor is in a table. A table is inserted from an 8Ã8 `TableGridPicker`
instead of two numbers typed into two dialogs.

**Â§4, numbering.** Section numbers are computed at display time from the page
tree and the heading levels, never stored â `CLAUDE.md` Â§6.7. `1`, `1.1`,
`1.1.1`; a Manual numbers its pages document-wide and continues into each
page's headings, a Collection numbers headings within the page only.

**Â§5, boxes.** Warning, Caution and Note, each a one-cell table with its own
fill, which is what survives a `toHtml()` round trip. A `QTextFormat` user
property does not â measured, not assumed â so the kind of a box is read back
from its fill colour.

**Â§6, pictures.** Click to select, eight handles to resize, drag to move,
right-click for Size 25/50/75/100 %, Original size, Align left/centre/right,
Replace pictureâ¦ and Delete picture.

**Â§7, header and outline.** The page's title and status moved into
`DocumentPageHeader`; "On this page" is a `DocumentPageOutline` list that
follows whichever view the page landed in. It and the attachments panel sit in
one `DocumentSideColumn` whose fold state is remembered, so neither can get
lost.

**Â§8, the library.** A filter box above the tree (Esc clears it) that keeps a
row when it or any descendant matches, and drag-and-drop that goes through the
same move code the Move toâ¦ menu item uses â so the refusals and the audit
entries are identical. A document row ends in an italic "+ New section" row.

**Â§9.1, lists.** Delete for a list entry nothing uses. Whether an entry is in
use cannot be asked of one module by another (`CLAUDE.md` Â§5), so core gained
`LookupReferences`: a registry each owner declares its own column into â core
declares `vessel.vessel_type_id`, the documents module its four â and
`LookupItemRepository::isInUse()` consults. Delete is offered only when the
answer is a definite no: a query that fails leaves the button disabled, because
a Delete offered on a guess is worse than no Delete.

**Three defects the new suites caught on their first run**, rather than
confirming what had been written:
1. **Every Caution read back as a Warning.** The box kind was matched with a
   per-channel tolerance of 12, and light red (253, 236, 236) is within 12 of
   light amber (253, 246, 227) on every channel. Replaced with nearest-fill
   matching on summed channel distance; the three fills are at least 19 apart
   by that measure.
2. **Every picture size and alignment read back as "no picture selected".**
   `reselectEndingAt()` built its cursor by copying `m_cursor`, which is null
   before the first click, and `setPosition` on a null cursor does nothing at
   all. It now builds the cursor on the document.
3. **The toolbar's overflow could not be tested at all** â and neither case was
   really passing. A widget that has never been shown receives no resize
   event, so both the wide and the narrow case reported whatever the first
   lay-out had decided. Proved with a throwaway probe compiled against
   `IconToolbar.cpp`, then fixed by giving `IconToolbar` a public
   `layOutFor(int availableWidth)`.

**Verification.** `build\` and `build-release\` both emptied first and used as
`CLAUDE.md` Â§10.2 requires â no other folder, neither deleted afterwards.
Configure and build from scratch in each, **0 warnings**, and the full suite
run in each: **104/104 suites, 1305/1305 cases** in `build\` (Debug) and
**104/104 suites, 1305/1305 cases** in `build-release\` (Release). `dist\`
redeployed from `build-release\ShipManagement.exe` with the app closed
(checked with `Get-Process`, and both paths read back before anything was
written), then `windeployqt --release`. SHA-256, identical because
`windeployqt` adds DLLs beside the exe without rewriting it:

```
build-release\ShipManagement.exe        41b77842822974536f8df8e0cf079e0ba5cad9a77427254c49119456c36238a2
dist\ShipManagement\ShipManagement.exe  41b77842822974536f8df8e0cf079e0ba5cad9a77427254c49119456c36238a2
```

The app was not launched â the developer asked for that, and Â§1 to Â§8 are
nearly all things only a pair of eyes can confirm.

**New suites.** `tst_DocumentAutosave` 15 (Â§2, Â§9.2), `tst_DocumentNumbering`
15 (Â§4), `tst_DocumentBoxes` 15 (Â§5), `tst_DocumentPictures` 16 (Â§6),
`tst_DocumentToolbar` 19 (Â§3), `tst_DocumentOutline` 10 (Â§7),
`tst_DocumentLibraryMoves` 20 (Â§8), `tst_LookupDelete` 13 (Â§9.1) â 123 new
cases.

**Assertions changed in existing suites, with reasons.** Three, each with the
reason written into the file beside it:
`tst_DocumentLayout` â two assertions inverted, because Â§1 opens the
attachments panel whether or not the page has files, where it used to open
only when it did. `tst_DocumentLibraryScreen` â an opened document's
`childCount()` 1 â 2, because Â§8 gives every document row an italic
"+ New section" row; and the fold-memory case rewritten, because the default
is now open, so what gets remembered is a fold rather than an unfold.
`tst_DocumentUnpublishedChanges` â the same `childCount()` 1 â 2, for the same
add row.

**Files over the ~300-line guideline (`CLAUDE.md` Â§9).** Â§11 asked for the new
editor code to be split "so no file passes ~300 lines". Twenty new classes
were written â forty files â and all but one are under it, the exception being
`DocumentPictureTools.cpp` at **314** (below). Three of the splits were made
for this rule alone and are named in the headers that explain them:
`DocumentPictureActions` out of `DocumentPictureTools` (the pointer half and
the command half), `DocumentInsertActions` out of `DocumentEditorToolbar`
(Table, Picture and Link each open something and then write), and
`DocumentPageSaveGuard` out of `DocumentPageView` (the autosave clock, the
status sentence and the two questions asked about unwritten work). Those two
came down: `DocumentEditorToolbar.cpp` 375 â **276** and
`DocumentPageView.cpp` 365 â **316**.

Four files are still over, and are named rather than hidden:
`DocumentLibraryTree.cpp` 315 â **362** and `DocumentsWidget.cpp` 318 â **359**
â both were already past the guideline before this round and already flagged
in `docs/roadmap-and-pending.md` as the next two to split, and both grew by
Â§8's and Â§7's wiring. `DocumentLibraryTreeBuilder.cpp` 279 â **336** (Â§8's add
row and the filter's re-apply) and `LookupItemRepository.cpp` 286 â **343**
(Â§9.1's `isInUse` and `remove`). `DocumentPictureTools.cpp` is **314** after
its own split. The seam for each is the same one the roadmap already named â
for the two screens it is the wiring itself, and moving it would mean making
most of each class public, which is why it was recorded rather than forced
here. Unchanged and over from earlier rounds: `VesselRepository.cpp` 435,
`ManagedFileStore.cpp` 424, `CertificateListWidget.cpp` 416,
`CertificateRepository.cpp` 413, `EndorsementRepository.cpp` 401,
`VesselAttachmentRoots.cpp` 342, `MainWindow.cpp` 332,
`CertificateCsvImporter.cpp` 311, `DocumentAttachmentRepository.cpp` 310,
`DocumentPageRepository.cpp` 305, `DocumentAttachmentActions.cpp` 303,
`CertificateCsvFormat.cpp` 302.

**Housekeeping (Â§12).** `CLAUDE.md` Â§11 and `docs/roadmap-and-pending.md` now
carry the order Â§12 sets: 5 this step, **6 Word import**, **7 printed
output**, 8 people & sign-in + approval, 9 office â vessel distribution,
10 forms/checklists/records, 11 audit reports & dashboard; later, links
between pages, templates and flowcharts in the editor. Word import and
printing moved ahead of sign-in because the developer asked for them first.

### Documents step 5 fixes â eight bugs, six improvements, a tidy-up (11 Dec 2026)

Spec `docs/documents-editor-fixes-spec.md`, committed on its own first
(`c9ed5cf`). It came out of the developer's own hands-on round after step 5:
he ran the application, listed what was broken and what was awkward, and the
spec is that list. One round, no migration â nothing in it touches the
schema.

**Each of Â§2's eight bugs was proved failing before it was fixed.** That was
the instruction and it earned its keep: one of the eight did not reproduce,
and two failed for a reason other than the one guessed.

| Â§ | The bug | How it was proved | Fix |
|---|---|---|---|
| 2.1 | "+ Add section" in the tree did nothing | 3 cases failed, `after.size()` 1 vs 2 | `7b3bfd7` |
| 2.2 | A heading looked like body text while being typed | `fontWeight()` 400 vs 700 | `7b3bfd7` |
| 2.3 | The table bar appeared inside a Warning box | 3 of 4 cases failed | `0251c12` |
| 2.4 | The publish dialog showed a Cyrillic month | `"11 Ð³ÑÑ 2026"` vs `"11 Dec 2026"` | `0251c12` |
| 2.5 | Picture Size/Align silently did nothing | **did not reproduce** | `f11bd81` |
| 2.6 | Clearing a page kept the old heading style | `headingLevel()` 2 vs 0 | `7b3bfd7` |
| 2.7 | The outline went stale | counting test: six paths announced nothing | `2a7e105` |
| 2.8 | "Draft Â· saved 12:46" stayed after Publish | `statusText().isEmpty()` FALSE | `2a7e105` |

**Â§2.5 is worth reading as a result in itself.** The developer saw Size and
Align do nothing on a right-click near a picture. The test written to prove
it **passed**: the code already widened the hit area and already fell back to
the picture under the cursor. So the report was answered honestly â the bug
is not in that code â and three tests were added to hold the behaviour where
it is, in case the cause was a near-miss the developer could not repeat.
What *was* real in that area was Â§3.4's blue wash: selecting a picture
selected the text around it, and `editor->textCursor().hasSelection()`
proved it, on the resize path and again on the move path.

**Â§2.4 was not one date in one dialog.** `QDate::toString()` and `QDateEdit`
both take `MMM` from `QLocale::system()`, so every month name in the
application was in the machine's language while the rest of the screen was
in English. `core/HouseDate` now holds the one pattern and
`widgets/HouseDateEdit` puts it on a date field, and
`tst_HouseDateFormat` sweeps the source: the first sweep named 5 files
spelling out their own `MMM`, the second 25 calling
`setDisplayFormat` without the locale.

**Â§2.7 and Â§2.8 were both about something that outlived what it described.**
The outline followed the page view, and only the page view emitted the signal
â so the six other things the middle column can show (a file, four kinds of
overview, the register) left the last page's headings on screen. The signal
moved up to `DocumentDetailView`, which is the one class that knows what the
middle column is showing, and now announces `nullptr` beside each of those
six. The draft status was the same shape of mistake: Publish turns a draft
into a revision and redraws the same page, and the status line went on
saying "Draft Â· saved 12:46" under a page that no longer had a draft.

**Â§3's improvements.** Heading numbers drawn beside the text, so "1.1
Purpose" reads as a heading and the number is still computed, never typed
(`282a51e`); **one word for one thing** â `DocumentWords` everywhere, with
`tst_DocumentWording` sweeping every string in the module's UI and failing on
a stray "page", four files allow-listed with their reasons; boxes that span
the text width; pictures without the blue wash, with an 8 px grab area and
the picture's own items first in the menu (`f11bd81`); **Settings gained a
Documents tab** (`ed17463`); and the empty-library invitation moved beside
its buttons.

**`IModule::createSettingsPage` is the one piece of shared code this round
added.** The two editable lists â owner departments, change types â were
reachable only from a dialog behind the library toolbar, and the developer
went looking for them in Settings. Rather than the shell learning about the
documents module, `IModule` gained a non-pure virtual returning `nullptr`,
`SettingsPage` asks every module after its four core tabs, and the module
returns the panel. **A later module adds a Settings tab and nothing else
moves.**

A correction belongs in this entry. Commit `282a51e`'s message claimed Â§3.4
and Â§3.5 "were done earlier". Â§3.4 was; Â§3.5 was not. `grep -rn
"createSettingsPage" src/` found nothing, which is how it was caught, and
Â§3.5 was then built for real in `ed17463`, whose message says so.

**Â§4, the tidy-up (`e78db89`).** Six files were over `CLAUDE.md` Â§9's ~300
lines; five came down past it, by eight new seams and with no behaviour
change â 1372 tests passed before and after.

`LookupItemRepository.cpp` 343 â **272** (`core/LookupItemWrites`);
`DocumentLibraryTreeBuilder.cpp` 336 â **300** (`DocumentLibraryContents`);
`DocumentPictureTools.cpp` 322 â **233** (`DocumentPictureDrag`);
`DocumentRichEdit.cpp` 363 â **264** (`DocumentImagePaste`,
`StoredImageDocument`); `DocumentPageView.cpp` 338 â **309**
(`DocumentPageStack`); `DocumentsWidget.cpp` 372 â **271**
(`DocumentPageWiring`, `DocumentFileWiring`); `DocumentLibraryTree.cpp`
370 â **321** (`DocumentLibraryReader`, and the drop rules moved into
`DocumentLibraryDrops`). Plus `DocumentTrailLabel`, because the
`Company âº Deck âº Mooring` line was written out three times with two
different separators.

Two of the seams are not the ones step 5 predicted. **There is no
`DocumentsWidgetWiring`:** `DocumentAttachmentWiring` already existed, so the
screen now has three small wiring classes, one per view of the middle column,
each handed the few pieces it joins â which is why none of the screen's
private members had to become public, the thing step 5 was worried about.
And **`DocumentLibraryDrops` installs its own rules on the tree**, because
thirty lines of drop lambdas in the tree's constructor were that class's
subject written in another class's file.

**`DocumentLibraryTree.cpp` is 321 and did not come down past the line.**
What is left is `reload()` and the selection â which row is current, which
document that opens, which row is waiting to be opened after a create. That
is one thing, and every way of cutting it needed `m_documentId` and
`reload()` handed back in, which reads worse than the long function. Said
plainly here rather than split for the sake of the number.

**Â§1 finished `--data-dir`** (`40c6f1f`): `tst_DataDirectoryOption`'s 13
cases, and `CLAUDE.md` Â§10.1 now names it as **the** way to run the
application for a look. Â§5's rule on running it â always `--data-dir` at a
fresh throwaway folder, always Claude Code's own build and never `dist\`,
and never touching the developer's own window â was approved by the
developer and is in Â§10.1 too.

**Â§3.7, the `Â»` toolbar overflow: left alone**, deliberately, as the spec
asked.

### The polish round before Word import â `docs/documents-polish-before-import-spec.md`

Five pieces, built in the order the spec gives, each committed on its own
after the full suite passed. The spec was committed first and alone
(`3de8038`), as asked.

**Â§1 â draft snapshots** (`a043221`). The one real gap the design review
found: an unpublished draft could be pasted over and lost, and History knew
only about published revisions. `document_page_draft_snapshot` (migration
019) keeps the last five copies of a page's unpublished draft, written
before the first save of an editing session, before a discard, and before a
restore. "Earlier drafts" is a group above the revisions in the History
dialog, which hides itself when there are none and now opens even for a page
with no published revision. Two skip rules, both found by a failing test: an
empty draft is not worth keeping (a fresh section has a title and no body,
so `hasDraft()` was true and every new section kept a snapshot of nothing),
and a draft identical to the newest snapshot is not kept twice. The discard
confirmation stopped saying "This cannot be undone", because it now can be.

The scenario was proved failing first, as the developer asked:
`pastingOverADraftLeavesTheEarlierTextRecoverable() '!earlier.isEmpty()'
returned FALSE`, with 2 passed and 5 failed before any wiring.

**The one real `DELETE` in the program** is in that table, and it is written
down in `CLAUDE.md` Â§6 rule 4 with both reasons and the date the developer
chose it (option (b), 15 Dec 2026): these rows are local working copies that
never sync and are never part of a package, so there is no deletion for the
other side to learn about, and they are not a record of anything â the audit
trail of what a document *said* is `document_page_revision`, immutable and
soft-deleted like everything else.

**Â§2 â Copy reference** (`e93f587`). The program computed "4.3.2", drew it
beside the heading, and gave no way to get it out; a DPA writing "see SMM
Â§4.3.2" retyped it, and retyped it wrong. Right-click a heading in the
editor, in Preview, in the reading view or a row of the library tree.
`DocumentReference::text` is one domain function because four menus ask for
it. The heading cited is the one the cursor is in â which needed
`DocumentHeadingNumbers` to answer for a cursor rather than for a whole
page. The first version of that walk counted one number per block;
`numbers()` holds one per *heading*, so it answered "1.1" for a cursor in
the paragraph above the first heading. The test caught it before the
developer could.

**Â§3 â reading mode** (`5bbb243`). F11 or the header's button; the tree, the
side panels and both toolbars go, and the text is centred at about 80
characters, 15% larger. Esc leaves and never enters. Ctrl+PageDown and
Ctrl+PageUp move between sections in the order the tree draws them. Three
things worth knowing: the header line stays, so a reader can always see
which revision they are reading; **the contextual table bar does not return
inside reading mode** (it follows the cursor, so hiding it once was not
enough â the suppression is asked of `DocumentTableTools`, which is what
`followCursor()` consults); and the heading-number strip moves in with the
text, because centring the text while leaving the numbers at the window's
edge put each number a hand's width from its heading. The side columns are
hidden whole rather than folded, so each panel's own fold state survives
untouched.

**Â§4 â the New document dialog** (`8c63ce9`). Manual, Collection and File
were three bare menu items, and the difference between the first two â one
revision for the whole manual, or one per page â governs how the document
is controlled for the rest of its life. Each kind's two sentences are now in
the dialog beside it, from `DocumentWords::kindExplanation`. The three items
stay and preselect; New documentâ¦ and the empty-library invitation open it
with the question still open. The dialog also asks for the number, which the
register's Â§2 wanted from the start, written in the same transaction as the
document's first section.

**Â§5 â the library tree** (`e30e205`). A responsibility pass, not a trim:
same 1421 tests, none changed. Five of the file's six jobs already had
classes of their own; the sixth, the selection, did not, and it was the one
with real state and real rules â what the screen was last told it is
showing, the row Qt drops while laying out a rebuilt tree, the
create-then-open handshake. That is `DocumentLibrarySelection` now. Two
rules stopped being written out more than once: "which document does this
row belong to" is `DocumentLibraryNode::owningDocumentId()` (it was spelled
out by hand in three places that had to agree, and when they disagreed the
screen showed a manual while no document was open), and the by-id document
lookup joined `DocumentLibraryContents`. `DocumentLibraryTreeFilter` now
keeps the text it filters by, which the tree had been holding for it.

**`DocumentLibraryTree.cpp` is 312, down from 357, and still not under
300.** The last dozen lines would have to come out of its constructor, which
is composition — the list of what this screen is made of — and splitting
that for the count is the line-count trim §5 asked for instead of. Said
plainly here rather than forced, which is what the previous round's entry
did at 321 for the same file and the same reason. The difference this round
is that the *job* came out, not just the lines.

One existing assertion changed, listed as §6 asks:
`tst_DocumentFirstSection::theNewSectionIsSelectedAndAskedToBeOpened`
answered a `QInputDialog` with a Name box, which §4 replaced. It answers the
New document dialog now — same timer, a kind to choose as well as a title —
and its message was reworded to match. Nothing about what it proves changed.

#### What the on-screen look found

The developer asked for a look at the four pieces in the running program
(CLAUDE.md §10.1): the Release build from `build-release\`, a throwaway
`--data-dir`, the developer's own window untouched. A Manual called *Deck
Manual* (SMS-DM-02) was made in it with two sections.

Three of the four were right as built. The New document dialog explained
all three kinds and kept **Create** dead until a kind and a title were
there. Copy reference put `Deck Manual (SMS-DM-02) §1.2` on the clipboard
from a right-click on the second heading, and said so in the status bar.
F11 took the tree, the side column and both toolbars away and left the
section; Ctrl+PageDown moved to section 2 and stayed in reading mode; Esc
put all of it back.

**§1 was unreachable.** ⋯ → History… was enabled on `state.hasPublished`
alone, so on a section that had never been published it was greyed out —
and that is the section where an earlier draft matters most, because there
is no published version to fall back to. The whole of §1 existed and
worked; nobody could get to it in the case it was written for.

Every test of §1 called `showHistory()` or the panel directly. Not one
asked whether a person could reach them. That is the gap, and the new test
closes it by pressing on the menu item's own `isEnabled()`:
`tst_DocumentDraftSnapshots::theHistoryItemIsReachableOnANeverPublishedSection`,
proved failing first.

The fix put the question where the others already live. `DocumentPageState`
gained `hasEarlierDrafts`, filled by `DocumentPageStatus` — the class that
exists so that one question has one answer, after "does this page have
unpublished changes?" had four. It now spans three repositories rather than
two. The ⋯ menu and the History action had been asking the same question
separately, which is how they came to disagree.

**Discard draft… stays greyed on a never-published section** and was left
alone. Discarding a draft means going back to what was published, and there
is nothing to go back to; the tree's Delete is the way to remove such a
section. That one is written down in the code and is still right.

A restore was then done end to end in the program: text written and left,
pasted over in a second session, History → Earlier drafts → Restore. The
earlier copy came back, and the pasted-over text was itself kept as
"Before restoring" — what the confirmation promises.

### Certificate Control v1.1, Part A — 17 Dec 2026

`docs/certificate-updates-spec.md` §1–§5, §9, and the Part A lines of §10 and
§12. Part B (§6–§8) is deliberately not started.

The round came out of the developer using the list on real data. Five
complaints, in the order the spec answers them:

**§1 A search box.** Seven fields, not the four on screen: list number,
name, certificate number, issuer, place of issue, applies-to and notes.
Several words all have to match, each in some field, so "IOPP dock" finds a
certificate whose number says IOPP and whose notes say dry dock. The
matching is `service/CertificateSearch`, a free function with no widget
anywhere near it. Ctrl+F puts the cursor in the box from anywhere on the
certificates screen; Esc in the box clears it.

**§2 A filter row and a sort drop-down**, in a new
`ui/CertificateListFilterBar`: Search · Status · Document · Sort by with ↑↓.
Status replaced the "Needs attention" checkbox and has nine entries;
Document has three; Sort by drives the table's own header sort, so it saves
through `TableHeaderSettings` exactly as a header click does, and a header
click moves the drop-down back. Under the table, "Showing 12 of 87" whenever
anything is narrowing, and when nothing matches, *"No certificates match.
Clear filters"* instead of a blank grid.

`CertificateListRows::build()` now takes one `CertificateListCriteria`
(category, status, document, search text) instead of a category and a bool,
and does all four narrowings itself — which is what made them testable
without a window.

**One deliberate change of behaviour.** `certificate-category-tabs-spec` §3
had the tab counts follow the attention checkbox. The new spec says they do
not follow search or filters, and the new spec wins: with a search box the
numbers would jump on every keystroke, and a tab is a place to go rather
than a result. The filtered number is what "Showing 12 of 87" is for. The
test that asserted the old rule was rewritten, with the reason in it.

**§3 Survey windows leave the attention line.** The real complaint: an
intermediate window is open for eighteen months and an annual one for six,
and a certificate sat in the attention line for all of it, so the line was
always full and meant nothing. Now one domain function,
`needsAttention(state, thresholds, today)`, answers for the ⚠ filter, the
category tallies **and** `CertificateAlertProvider` — which counts *through*
`CertificateListRows`, so the badge and the filter cannot disagree. That was
on the debt list and is now struck off.

An open window counts only inside the new **Survey window closing**
threshold — `app_setting.survey_closing_days`, migration 020, default 30,
bounded 1–365 and never more than Due Soon, edited on the Alerts tab. The
row is otherwise unchanged: still coloured, still reading "Survey Due", and
its reason line now ends "— closes in 12 days" once it is counting.

**§4 Dates are typed as `dd/MM/yyyy`.** `HouseDate` now has two patterns:
`dateFormat()` (`dd MMM yyyy`) for reading, unchanged, and `entryFormat()`
(`dd/MM/yyyy`) for typing. `HouseDateEdit::apply()` changed, so **every date
field in every module changed with it**, the documents publish dialog
included.

A real Qt defect turned up here and was proved with a probe before anything
was written: with the format's own separator, typing `16/12/2026` gave
**16 Jan 2000**, because Qt steps a section the finished day has already
stepped and the `12` falls into the year. `16122026` and `16.12.2026` were
fine. `apply()` now installs a small event filter that remembers which
section the last digit was in and steps only when the digits have not
stepped already. All four forms — digits, slashes, dots, dashes — give the
same date, and `tst_HouseDateFormat` holds them there.

**§5 An "Attached" column**, from `certificate_attachment.created_at`, which
was recorded all along and never shown. The UTC instant shown as a local
date. The 📎 tooltip now reads *"Attached 12 Dec 2026 — click to open"*, and
the Edit dialog's promise that the attached document stays as it is now says
when it arrived. The active attachments are read **for the whole vessel in
one query** and carried on the row, so the renderer asks nothing per row.

**§9 Code size.** `CertificateListWidget.cpp` was **416 lines and is now
387**, against a spec that only asked for it not to grow. The table, its
columns, its saved header, the empty state and the count line went into
`ui/CertificateListTableArea`; the four controls into
`ui/CertificateListFilterBar`. `CertificateAttachmentRepository.cpp` went
264 → 316 for the new whole-vessel query, and the two queries now share one
builder; it is still ~5% over the ~300 line, which is reported rather than
hidden. `CertificateState.cpp` reached 325 with `needsAttention()` inside
it, so that function moved to `domain/CertificateAttention.h/.cpp` — same
layer, same folder, and a real seam: one says what is *true* of a
certificate, the other whether what is true is worth interrupting somebody
about. 290 and 36 lines now.


**Sorting, which the spec asked for in passing and which was wrong.** Blank
dates sorted to the *top* when a column was reversed, so turning Expiry
round brought a screenful of "does not expire" to the front. `QTableWidget`
reverses `operator<` for a descending sort, so a comparison that does not
know the direction cannot keep anything at one end; `ui/BlankSorting` is the
one place that looks it up, used by `DateItem` and the new `NumberItem`
(Days Left). The Expiry cell is now a `DateItem` with words of its own, so
the column sorts by date instead of alphabetically — sorted as text,
"Does not expire" landed between December and February.

Two tests had to be changed for reasons worth naming: the column count
assertion (9 → 10) and three suites that read the Document column as "the
last one", which it no longer is.

New suites: `tst_CertificateNeedsAttention` (the rule, the 30/31-day edge,
and the badge equalling the ⚠ filter's row count on the same data) and
`tst_CertificateListFilterBar` (the controls, the count line, the empty
state, both sort directions, the Attached column). Extended:
`tst_CertificateListRows` (every Status entry, Document, search over all
seven fields, combinations), `tst_AppSettingRepository` (migration 020 adds
the column with 30, it saves, both limits hold), `tst_HouseDateFormat`.

## Decisions confirmed by the developer


- **A property assertion is not a proof that something is visible.** The
  category tabs' first build stored a red text colour, reported it through
  `tabTextColor()`, passed its tests — and drew nothing, because the
  Windows 11 style ignores a per-tab text colour
  (`certificate-category-tabs-spec.md` §6). Anything whose whole purpose is
  to be *seen* needs a check on what was painted: `grab()` the widget with
  no style forced and read the pixels. Added after the developer found it on
  screen, which is also why the on-screen checks are a real step in every
  round and not a formality.
- `schema_version` **carries the full column set from `CLAUDE.md` §6.5**,
  including `origin_node` (`'LOCAL'`) and `revision` (always `1`) —
  correcting an earlier note here that said it was exempt. It never actually
  was; the table has always required both. See "Outstanding technical debt"
  below if the exemption is still wanted later.
- The `singleton` column on `installation` **stays** — the database enforces
  the single-row rule rather than the application remembering it.
- `created_by = 'SYSTEM'` for migration records until a user system exists.
- SQL comments being stripped from the copy SQLite stores is accepted; the
  files on disk are untouched.
- Certificates belong to a **vessel**. There is no equipment registry anywhere
  in this project. Equipment certificates are ordinary certificates with a
  free-text `applies_to` field.
- Annual and intermediate surveys are **parallel tracks** by default
  (`intermediate_mode = 'ADDITIONAL'`), per the developer's reading of HSSC.
  `REPLACES_ANNUAL` is available per certificate type for the cases that
  substitute, such as the Cargo Ship Safety Equipment periodical survey.
- An overdue survey invalidates the certificate regardless of its expiry date.
- CSV before `.xlsx`. No new dependency until the simple version proves
  insufficient.
- Migration 002 creates the `vessel` table during step 3, resolving the
  ordering problem where the wizard needed a vessel to point at before step 4
  created the table.
- IMO numbers are validated by check digit at every entry point, and stored
  as TEXT.
- Installation mode is permanent. No change UI, and no password — that would
  be a source-code constant with no user system behind it. Becomes an
  Administrator action at step 15. Until then, the recovery path for a wrong
  choice is to delete the database file and relaunch, which is safe only
  because the wizard runs before anything can write.
- The mode is displayed permanently in the UI so a wrong choice is noticed
  immediately rather than after data entry.
- The IMO check-digit validator lives in `core/ImoNumberValidator`, not under
  a module's `domain/` folder, because both the wizard (core) and the future
  Vessel CRUD form need it without either depending on the other.
- `0000000` passes the check-digit formula (every digit zero sums to zero).
  Left as-is deliberately — the formula stays pure with no special-casing
  for implausible-looking numbers, and a unit test pins the behaviour so it
  can only change on purpose.
- `installation.vessel_id` â `vessel.id` is enforced by the write
  transaction, not by a database foreign key — migration 001 never declared
  one, and SQLite can't add a constraint to an existing table without a
  rebuild. Not worth doing for a single-writer local file; the transaction
  already prevents an orphaned row. `docs/first-run-wizard-spec.md` §5 has
  been corrected to describe this accurately.
- The vessel screens split by installation mode rather than sharing one
  widget: `VesselListWidget` (OFFICE) and `VesselDetailPage` (VESSEL) are
  separate classes built around the same `VesselEditForm`, instead of one
  screen that hides Add/Delete when in VESSEL mode.
- Removing a vessel from the fleet is out of scope until a module that
  depends on vessels exists to design the rule against (see
  `docs/vessel-crud-spec.md` §2).
- `CertificateCategory::Unset` is a real enum value, approved as a
  deliberate exception to "no sentinel values" — it exists purely so
  `create()`/`update()` can reject a certificate with no category chosen,
  which a plain three-value enum can't represent. It's never written to the
  database (`categoryToCode()` returns an empty string for it, on purpose)
  and every switch over `CertificateCategory` in the codebase already
  handles it explicitly. The distinction that matters: this is a
  UI/validation state, not a fourth kind of certificate.
- No foreign key on `certificate.vessel_id` â `vessel.id`. Same trade-off as
  `installation.vessel_id` in step 3, and resolved the same way for
  consistency: nothing in this schema uses a `REFERENCES` clause yet, every
  repository already re-validates its own scope and existence checks
  defensively (`checkVesselAllowed()`), and soft deletes mean rows are never
  actually removed, so the orphan risk an FK guards against barely exists
  today. The trade-off worth remembering: a real FK would catch a bad
  `vessel_id` from a future non-UI write path — a CSV import (step 11) is
  the concrete example — at the database layer for free, without relying on
  every future writer remembering to call the repository. Revisit this when
  step 11 (CSV import) or the sync engine is designed, since those are the
  first paths that write outside the repository's own validation.
  **Updated by step 13.** CSV import (renumbered to step 13) turned out
  not to be the bypass this worried about: `CertificateCsvImporter`
  issues no SQL of its own, and every write goes through
  `CertificateRepository::create()`/`update()`, which still runs
  `checkVesselAllowed()` on every call. The vessel on a row is also
  always the one selected on screen, never read from the file, so a
  crafted `Vessel IMO` or `Id` cell cannot aim a write at another
  vessel's data even without a database-level FK. The gap an FK would
  still close — nothing below the repository layer enforces it — remains
  exactly as described above; it's just that step 13 didn't turn out to
  be a path that reaches below that layer. The sync engine, whenever it
  arrives, is still the next real candidate to revisit this against.
- The "No." field (`list_number`) is a single free-typed box with a live
  validator, not two separate boxes for number and letter — tried, rejected
  by the developer as fiddly to fill in during data entry. The format
  restriction (digits, then letters) is what makes a single box safe: it
  guarantees the value can always be split unambiguously for sorting.
  **Updated by the list-number-prefix round.** The restriction is wider
  now — an optional short letter prefix, with or without a dot, ahead of
  the digits — to match the developer's own company-wide reference
  numbering (`S1`, `P.6`, `EU.9`, and six more annexes). The single-box
  reasoning above is unchanged; only what the box accepts grew.
- Certificates sort by group before they sort by number: the plain numbers
  first, then each of the company reference sheet's eight prefixed annexes
  together, in that sheet's own section order — not alphabetically. The
  developer chose this explicitly over the simpler, zero-maintenance
  alphabetical alternative, so the list's shape matches the paper form
  it's replacing rather than an arbitrary (if tidier) ordering.
- No pick-list or catalogue was built from the developer's S-14 reference
  sheet, by explicit choice — every certificate on every vessel is still
  typed in by hand. Widening what the "No." field accepts was judged
  worth doing on its own; building a shared list of the sheet's ~200
  entries to choose from was judged a separate, bigger feature, and one
  that would reopen step 5's "no shared `certificate_type` table"
  decision rather than sit quietly alongside it.
- The certificate list's default sort changed from Name to `list_number`
  ascending. This matters to the developer beyond convenience — the fleet
  refers to certificates by this number in day-to-day communication (e.g.
  "Certificate 15D") specifically so the full name doesn't have to be
  typed out, so the list needs to read in that order without the user
  having to click anything.
  **Updated by the usability fixes round.** This is now the *first-run*
  default only. `TableHeaderSettings` persists the header's whole state,
  including the sort indicator, the same way it persists column widths —
  so the moment a user sorts by a different column, that is what they
  get back on this computer next time, until they sort it again. Decided
  deliberately: "how I last arranged this list" is one setting, not two,
  and the alternative (re-forcing `list_number` ascending every launch
  regardless of what the header remembers) would make widths persist but
  sort not, which is the more inconsistent of the two options. `docs/certificate-crud-spec.md`
  §8.2 has been corrected to describe this.
- Deleting more than one certificate at once is possible
  (`ExtendedSelection` on the certificate list), but every other
  selection-driven action — Renew, the extension button, Attachment —
  stays single-certificate by treating "more than one row selected" as
  no selection at all, the same as zero. One rule
  (`CertificateSelection::singleRow()`), not a separate check at each
  button.
- A bulk delete runs as a best-effort loop with **no** outer transaction
  around it — each certificate's own `softDeleteWithChildren()` already
  transacts on its own, SQLite has no nested transactions, and the
  developer's preference is that one certificate failing should not
  silently block deleting the rest of a batch.
- The scratch folder a hand-built CSV import is drafted in
  (`Claude outputs/`, at the repo root) is explicitly **not** tracked by
  git — it may hold real fleet data, and the project's `git add -A`
  habit means anything not ignored is one commit away from being
  permanent. Added to `.gitignore` with a comment explaining why, rather
  than deleting the folder or its contents.
- **Superseded by addendum 2.** Endorsements were add-only through step 6;
  attachment addendum 2 added edit (an UPDATE onto the same row) and
  delete (soft-delete), reached from the certificate's own Endorsements
  section via Edit/Delete buttons alongside Add.
- Extensions have no table and no parameter in `computeCertificateState()`
  yet — deferred to a dedicated build-order step (11, after Renewal)
  rather than half-building them alongside endorsements.
- `AlertThresholds` ships with hardcoded 30/60/90-day defaults; every call
  site takes it as a parameter, never a constant, specifically so a real
  Settings screen (build-order step 8, before Alerts) can make them
  editable without touching `computeCertificateState()` itself.
- `INITIAL` and `RENEWAL` are valid, storable survey types, but
  `computeCertificateState()` never matches an endorsement of either type
  against a window — only `ANNUAL` and `INTERMEDIATE` drive the
  anniversary calculation.
- The build order (`CLAUDE.md` §11) grew from 13 to 15 steps during step
  6's design discussion: "Settings & `app_setting`" inserted as step 8
  (before Alerts), "Extensions" inserted as step 11 (after Renewal),
  everything after renumbered accordingly.
- The certificate list's status colour scheme is the developer's own,
  overriding an earlier draft that grouped Expiring Soon/Survey Due/Survey
  Overdue away as separate labels: all seven `DisplayStatus` values stay
  visually distinct as text, with red covering three of them (Expired,
  Survey Overdue, Critical) rather than red being reserved for only the
  most severe. Reasoning confirmed directly: severity should escalate
  through white â light green â yellow â orange â red, and Critical
  belongs at the same visual urgency as an already-broken certificate
  since it means action is needed right now, even though the certificate
  itself hasn't failed yet.
- No commands that delete or overwrite the application's real data folder
  may run for any reason, including manual visual verification — see
  `CLAUDE.md` §10.1. A throwaway data directory is required for any manual
  run of the app used to look at something rather than to keep the data.
- `app_setting` is a fixed-column singleton table, the same shape as
  `installation`, not a generic key/value table — simpler to read, at the
  cost of a migration to add each future setting. With exactly one thing to
  store today, that trade-off favours simplicity.
- The three alert thresholds must be strictly increasing
  (`criticalDays < expiringSoonDays < dueSoonDays`), enforced with a
  friendly named-pair message ahead of the raw database CHECK constraint —
  not just validated for positivity alone.
- `AppSetting`/`AppSettingRepository` are core-owned and carry zero
  dependency on the certificates module; the one-line-per-field translation
  into the module's own `AlertThresholds` happens inside
  `CertificateListWidget::reload()`, on the module's side of the
  architecture boundary, keeping `CLAUDE.md` §4's "dependencies point
  downward only" rule intact without touching any already-tested step 6
  code.
- Settings is visible in both installation modes with no role gating —
  consistent with the project's stated approach of building role-based
  access last, on top of already-working functionality, rather than
  designing around it from the start.
- The alert banner shows one row per vessel with something outstanding,
  each with its own View button, rather than a single fleet-wide count —
  settled after the simpler version turned out to have a real gap: with
  one ambiguous count, a click had nowhere honest to land in OFFICE mode
  once more than one vessel could be responsible for it. VESSEL mode
  reuses the identical row logic; it simply never has more than one row.
- Native OS toast notifications are out for now in favour of an in-app
  banner — cross-platform behaviour for `QSystemTrayIcon` varies too much
  across Windows/macOS/Linux (notably macOS's notarization requirement) to
  be predictable for a beginner-maintained cross-platform build. Revisit
  once the app is actually being built and tested on all three platforms.
- The sidebar badge and the alert banner use the identical severity rule
  the certificate list's own "needs attention" filter already uses
  (`DisplayStatus != Valid`) — deliberately one definition of "needing
  attention" across the whole app, not three that could quietly drift
  apart.
- Renewal edits the same certificate row in place. There is no new row, no
  link between an old and new certificate, and `previous_certificate_id`
  (left absent since step 5 "for exactly this reason") turned out to have
  no reason after all — it stays permanently unused. The module's job is
  tracking current certificates, not preserving a history of past ones.
- A renewal clears all of the certificate's recorded endorsements. This is
  not required for correctness — `SurveySchedule::anniversariesOf()` was
  already correctly anchored to `expiryDate`, not `issueDate`, since step 6,
  so a fresh schedule is computed automatically the moment new dates are
  saved, and old endorsements would simply be ignored as predating the new
  cycle's first window either way. The clear happens purely because the
  developer doesn't want old survey history kept once a certificate has
  moved on to its next cycle.
- File/document attachment during renewal (adding a new file, archiving the
  old one) is explicitly out of scope for step 10 — no file storage exists
  anywhere in the app yet. Deferred to the future Document Management
  module.
- Renewal is reached through a dedicated **Renew** button, kept separate
  from the existing double-click-to-edit action, so an ordinary edit can
  never accidentally trigger the endorsement-clearing side effect.
- A short-term extension is a **separate record**, not an edit to the
  certificate — the opposite shape from renewal. The certificate's own
  `issue_date`/`expiry_date` are never read from or written to by
  anything in the extension flow; only the extension's own expiry date
  governs what the list shows and what the alert system counts while one
  is active.
- While an extension is active, the certificate's own survey schedule is
  genuinely suppressed, not just hidden — a short-term certificate is
  assumed to always be too short-lived to have its own annual/intermediate
  cycle, so there is nothing real to evaluate during that window.
- Renew is disabled while an extension is active, since renewing starts a
  fresh cycle and that doesn't fit while the problem the extension bridges
  is still open.
- Resolving an extension **soft-deletes** it rather than clearing it like
  an endorsement on renewal — unlike an internal survey stamp, this is a
  real document from an outside authority, worth keeping even though no
  screen browses that history yet.
- A certificate's own attachment and an extension's own document are
  **two independent mechanisms**, never shared — correcting my own first
  proposal to merge them. An extension never touches the certificate's
  real document, mirroring step 11's "an extension never touches the
  certificate's own dates."
- Attaching a whole folder works identically to attaching a single file
  (same naming, same archive-on-replace, same "open" action) — the
  folder itself is renamed to the generated name; files inside it keep
  their own names untouched.
- No file-type restriction on attachments, and no plan to add one —
  explicitly declined by the developer as unnecessary complication.
- An attachment is reachable from both the certificate list (a
  standalone Attachment button) and folded into the renewal and
  extension dialogs, rather than only one of the two.
- **Superseded by addendum 2.** Step 12 through the first addendum had no
  "remove attachment entirely" action — every path was "replace," never
  "clear to empty" (see `certificate-attachment-spec.md` §10). Addendum
  2 added Delete Attachment and Delete Certificate, both a genuine file
  delete with **no** archive copy — deliberately the opposite of
  replace, since a delete exists to correct a mistake rather than to
  record a supersession worth a trail.
- A vessel's attachment folder is a **hard requirement**: with none
  configured, every attach entry point refuses outright rather than
  falling back to anywhere else, including the old installation-wide
  folder. The developer's own reasoning: every vessel needs its own real
  folder in the office regardless of how it gets there technically (a
  synced Google Drive folder was named as one future possibility, with
  no code written toward it yet — the folder chooser is generic on
  purpose).
- Changing a vessel's attachment folder **moves its existing documents**
  to the new location rather than leaving them behind — explicitly
  preferred by the developer over the simpler "just point at the new
  folder" option.
- The attach control in the certificate dialog is offered in **both**
  Add and Edit, not Edit/Renewal alone — the document is just as often
  already in hand when a certificate is first entered as it is at
  renewal time.
- The Document column indicator is a **plain icon only** — no filename
  shown — doubling as both "something is attached" and "click here to
  open it," reached by a single click with no row selection needed
  first.
- Issue Date returns to the certificate list, placed directly after
  Name — it had left the screen at step 7 in favour of a "what needs
  attention" focus, and comes back now for exactly the per-vessel-folder
  cross-check use case the developer described: receive or renew a
  certificate, check its status, and decide when to act.
- The vessel's attachment folder is now **flat** — no `attachments/`
  wrapper, no per-certificate subfolder, no `extensions/` subfolder.
  Everything the vessel has attached sits directly in the folder the
  developer chose, told apart by filename alone. One subfolder survives:
  a single shared `archive/` per vessel, not one per certificate —
  explicitly confirmed after an early misunderstanding on my side (I
  first read "no archive folder should be" as "stop archiving
  entirely"; the developer meant "no archive subfolder *per
  certificate*," i.e. keep archiving, just flatten where it lives).
- A vessel's folder is now claimed by a hidden `.ship-management-vessel`
  marker file rather than by its structure (there is no longer a
  structural difference to check once the layout is flat). The marker
  moves with a `changeRoot()` but is explicitly excluded from the
  documents that move with it.
- An attached file's name now carries whichever of the certificate's
  expiry date, its next annual survey window, and its next intermediate
  survey window is **soonest** — so the filename itself shows what needs
  attention next, even looking at the files directly rather than at the
  app. Computed once, at the moment of attaching; the schedule moving on
  afterwards does not rename a file already on disk.
- Deleting a certificate removes the real files the database still has
  live paths for, but deliberately does **not** sweep the shared
  `archive/` folder for that certificate's older, already-archived
  copies — accepted as a permanent limitation, not a gap to close later,
  because once a file is renamed into the shared archive there is no
  reliable way back from it to the certificate it came from.
- Deleting a certificate or an attachment is a genuine file delete with
  no archive copy, deliberately the opposite of what replacing a
  document does — a delete exists to correct a mistake, not to record a
  supersession worth a trail. The database rows are still only ever
  soft-deleted, never hard-deleted, same as everywhere else in the app.

## Outstanding technical debt

- No SQLite viewer installed on the machine. DB Browser for SQLite is the
  suggested tool — a viewer the developer runs, not a project dependency.
- Qt Creator breakpoints not working (see Environment above).
- `schema_version` requires `origin_node` and `revision` even though it's
  local bookkeeping that never replicates (see the corrected decision
  above). Actually exempting it needs a table rebuild, not a plain `ALTER
  TABLE` — SQLite migrations can't drop `NOT NULL` columns in place. Low
  priority: the current state is stricter than necessary, not looser, so
  nothing is broken by leaving it. Worth a dedicated migration if it starts
  to matter.
- `core/VesselRepository.cpp` is 312 lines, over the ~300-line guideline in
  `CLAUDE.md` §9 (step 4's own report said 280 — verified against the actual
  file, which is 312). Not split now: its six methods are cleanly separated
  and there's no single obvious seam to extract, unlike the statement
  splitter pulled out of `MigrationRunner`. Watch it — if it grows again in
  a later step, that's the moment to pull out something real.
  - **Updated by the vessel archive round: it grew, to 522 lines**, which
    is the "later step" that entry was watching for. The awkward part is
    that §9's two rules now pull against each other here — the natural cut
    is reads from writes (the way the *tests* are already split into
    `Scope` and `Writes`), but that would put one class across two files,
    which §9 also forbids. Options are a `VesselReadRepository` /
    `VesselWriteRepository` pair, a private implementation struct, or
    accepting the size for a class that is genuinely one cohesive thing.
    A decision worth making deliberately rather than at the end of a
    feature round.
  - **Updated again by the archive follow-up round: 557 lines**, up from
    522 despite `archive()` and `restore()` now sharing
    `checkArchiveChangeAllowed()` and `writeArchivedFlag()`. §10.1's
    `findImoNumberHolder()` and `imoNumberConflictMessage()` landed in the
    same file in the same round and added more than the deduplication
    removed. 394 of those lines are code, the rest comments and blanks.
    Further deduplication will not close a 250-line gap; the next real
    move is extracting a collaborator, and the IMO-conflict logic (~75
    lines, genuinely separable, no dependency on the rest of the class) is
    the obvious one. Still not split across two files, per §10.2.
- ~~`src/app/VesselListWidget.cpp` is 319 lines after the vessel archive
  round~~ — **resolved by the archive follow-up round.**
  `VesselArchiveActions` was extracted exactly as predicted here, and the
  widget is back to **220 lines**.
- ~~`VesselRepository::isImoNumberTaken()` filters to `is_deleted = 0`,
  but `migrations/002` declares `imo_number TEXT NOT NULL UNIQUE` with no
  such condition~~ — **resolved by the archive follow-up round
  (`vessel-archive-spec.md` §10.1).** The check no longer filters archived
  rows, so it sees what the constraint sees, and it now names the archived
  vessel holding the number rather than letting SQLite's raw constraint
  text reach the user.
- `modules/certificates/data/CertificateRepository.cpp` is now ~310 lines,
  over the same guideline, having grown past it while adding the `No.`
  field's handling. Same call as `VesselRepository.cpp`: no obvious seam,
  not split now, but this is the file step 6 (endorsements) will touch
  next, so it's the one to watch most closely.
- `tests/modules/certificates/tst_CertificateRepositoryValidation.cpp` is
  now ~301 lines, also just over the guideline, for the same reason (the
  new `list_number` validation tests). Same call: not split now.
- ~~The first-run wizard (step 3) still lets a duplicate IMO number fail
  with the raw SQLite constraint text~~ — **dropped by the housekeeping
  round (`housekeeping-round-spec.md` §7), not fixed.** It cannot happen:
  the wizard only runs when there is no installation row, and vessel rows
  only exist after an installation has been set up, so the vessel table is
  always empty when the wizard writes to it. Recorded here so it is not
  raised a third time.
- ~~`MainWindow.cpp` uses `QSignalBlocker` without including
  `<QSignalBlocker>` directly~~ — **resolved by the housekeeping round
  (§6).** The explicit include is in.
- `modules/certificates/data/CertificateRepository.cpp` (~310 lines) and
  `tests/modules/certificates/tst_CertificateRepositoryValidation.cpp`
  (~301 lines) are both still over the ~300-line guideline, unchanged
  since step 5 — step 6 touched neither. Still no obvious seam; still
  watching, not splitting.
- Step 6's own new files stayed well under the guideline, including after
  the `CertificateState.cpp`/`SurveySchedule.cpp` split (each ~175–180
  lines) — no new size debt from this step.
- Step 7's new/changed files are all well under the guideline too
  (`StatusItem.cpp` is under 90 lines; `CertificateListWidget.cpp` grew but
  stayed under 300). No new size debt from this step either.
- The exact mechanism behind the `%APPDATA%` vs. virtualized-path split
  described in the Environment section above is not fully understood — only
  that it exists and is dangerous to assume around. Worth investigating
  properly (rather than just avoiding) if it ever blocks something more
  than a manual visual check, e.g. if a future backup/restore feature needs
  to know the real path reliably.
- The certificate list does not live-refresh its already-rendered rows when
  thresholds are changed on the Settings screen without an intervening
  `reload()` trigger. Accepted as shipped (see step 8's judgment call 6
  above) — resolved as a non-issue by step 9, which turned out not to need
  a cross-screen "settings changed" signal after all: the badge/banner
  recompute independently from their own repository reads rather than
  listening for one.
- Step 8's own new/changed files stayed comfortably under the ~300-line
  guideline (`AppSettingRepository.cpp` ~140 lines, `SettingsPage.cpp` ~170
  lines) — no new size debt from this step.
- `CertificateAlertProvider::attentionByVessel()` runs its full
  N+1-per-vessel sweep twice at every startup (once for the banner check,
  once for `refreshAlertBadges()`), and again on every
  `certificatesChanged()` emission. Accepted at this app's target fleet
  size, same call as the per-vessel N+1 pattern itself; first thing to
  look at if startup or a reload ever feels slow.
- The alert banner is a startup snapshot and does not live-update its own
  rows if the underlying data changes while it's still showing (only the
  sidebar badge stays live within a session). Accepted as shipped — the
  banner already reflected the truth at the moment it was shown; revisit
  only if a long-running session without a restart turns out to be a real
  usage pattern worth the extra complexity.
- Step 9's own new/changed files stayed under the ~300-line guideline
  (`CertificateAlertProvider.cpp` ~90 lines, `AlertBanner.cpp` ~115 lines,
  `MainWindow.cpp` grew but stayed comfortably under 300) — no new size
  debt from this step.
- `modules/certificates/ui/CertificateListWidget.cpp` grew past the
  ~300-line guideline across steps 9–11 (433 â 434 â 566), and was split
  immediately after step 11 — see "`CertificateListActions` refactor"
  above. Now **396 lines**, still over guideline but with no remaining
  seam as clean as the one already pulled out; accepted as shipped.
  Worth a fresh look if step 12 (Attachments) pushes it further.
- Step 10's and step 11's own new/changed files otherwise stayed well
  under the guideline (`EndorsementRepository.cpp` grew by ~15 lines,
  `CertificateEditDialog.cpp` is 227 lines, `CertificateExtensionRepository.cpp`
  is 246 lines, `CertificateExtensionDialog.cpp` is 98 lines,
  `CertificateState.cpp` is 215 lines) — the size debt above is
  concentrated entirely in `CertificateListWidget.cpp`.
- `MACOSX_BUNDLE $<CONFIG:Release>` (see "Producing a Release build"
  above) is not documented as a CMake-supported use of that property the
  way `WIN32_EXECUTABLE` is — it's read at configure time to decide the
  target's bundle layout. Inert on Windows today, so nothing is broken;
  on macOS it will likely be treated as an always-truthy non-empty string,
  making *every* config a bundle rather than gating by Release. Fix when
  someone first builds on a Mac: either an `if(APPLE)` block reading
  `CMAKE_BUILD_TYPE` directly, or simply leaving `MACOSX_BUNDLE` always
  `TRUE` — a bundle is the normal shipping form on macOS regardless of
  config, so that may turn out to be the right answer anyway, not a
  workaround.
- `main()` has no way to point the database at anywhere but the real
  `%APPDATA%` folder — it always calls `Database::defaultPath()`. This is
  why `CLAUDE.md` §10.1's "point any manual run at a throwaway data
  directory" has no mechanism behind it today. A `--data-dir` argument
  would give it one, and would also let a future verification pass check a
  screen without going near the real fleet data. **Still open, now in two
  layers rather than one.** Step 12's `ManagedFileStore::setRootPathOverride()`
  still only redirects where *attachments* go, with no effect on
  `Database::defaultFilePath()` itself. The attachment addendum adds a
  second layer on top: `VesselAttachmentRoots::rootForWriting()` checks
  that same override first, then a *vessel's own configured folder* —
  so a manual run against the real database also attaches real documents
  into whichever folder each real vessel is actually pointed at, unless
  the override happens to be set. All three gaps (database path,
  installation-wide override, per-vessel folder) share the same root
  cause and the same fix: a `--data-dir` argument plumbed through to all
  three. Worth adding next time `main.cpp`/startup is touched for
  another reason.
- **Updated by addendum 2** (counts below are current, verified directly
  with `wc -l`, not carried over from the previous entry). Of the five
  files the first addendum left over the ~300-line guideline,
  `CertificateEditDialog.cpp` is **resolved** — down to 218 lines, since
  `EndorsementSection` was split out of it for addendum 2's own reasons
  and happened to pull it back under the guideline as a side effect —
  and `CertificateListActions.cpp` **improved**, from 320 down to 306,
  for the same reason (`CertificateAttachmentActions` was split out of
  it). `core/VesselRepository.cpp` is **unchanged** at 366 — addendum 2
  did not touch it. Two grew further: `core/ManagedFileStore.cpp` from
  328 to **424 lines** (`deleteAt()`, `entriesIn()`,
  `moveNamedEntries()`, though `FileTree.cpp`/`.h` were split out of it
  along a real seam at the same time, which is what kept the growth to
  this rather than more). `CertificateListWidget.cpp` from 481 to **485
  lines** — essentially flat, and still the single most over-guideline
  file in the project. Two more newly crossed the guideline this
  addendum: `modules/certificates/data/EndorsementRepository.cpp`, from
  comfortably under 300 to **414 lines** (`update()`, `softDelete()`,
  `loadParentOfEndorsement()`), and `core/VesselAttachmentRoots.cpp`,
  new in the first addendum and under the guideline then, now **330
  lines** (the marker file logic, `moveNamedEntries()`-based folder
  change). `modules/certificates/data/CertificateRepository.cpp`, long
  since over the guideline, grew again to **402 lines**
  (`softDeleteWithChildren()`). None split further — Claude Code's own
  call, which I'm accepting: each is one class's whole implementation
  with no seam that wouldn't just spread that one class across two
  translation units, unlike the UI splits above which had a genuine
  conceptual boundary (the document vs. the certificate's lifecycle;
  the certificate's own fields vs. its endorsements). Watching all five;
  `CertificateListWidget.cpp` remains the first candidate to look at if
  this screen is touched again.
- Step 12's new/changed files mostly stayed well under the ~300-line
  guideline (`ManagedFileStore.cpp` 259 lines, `CertificateAttachmentRepository.cpp`
  228 lines, `CertificateEditDialog.cpp` 286 lines). The one exception:
  `CertificateListActions.cpp` grew to 319 lines in the step right after
  it was extracted from `CertificateListWidget.cpp` for being too long —
  accepted as shipped (see step 12's judgment call 3 above), not split
  again for 19 lines.
- The service-layer scope-check-after-file-copy ordering in
  `CertificateAttachmentService::replaceCurrent()` — accepted as a
  documented gap, not fixed; full reasoning under step 12's judgment
  call 2 above. Revisit if a second caller of the service (outside the
  UI) ever appears.
- **Resolved for step 12.** Commit `04ab243`'s leading UTF-8 BOM was
  amended away in place (new hash `fdf2e22`, tree identical, pushed with
  `--force-with-lease` before anything was built on top of it). Step 10's
  `8ba1347` still carries its own BOM and stays that way — nine commits
  back, fixing it needs an interactive rebase of everything after it,
  not worth the risk for a cosmetic character. The real cause was never
  fully root-caused (something in how PowerShell 5.1 feeds a native
  command's stdin, not `Out-File` and not a plain pipe — both were tried
  and both still produced a BOM), but the working fix doesn't depend on
  knowing why: write the message file with
  `[System.IO.File]::WriteAllText($path, $msg, (New-Object
  System.Text.UTF8Encoding $false))`, check the file's own first bytes
  are `53 74 65 70` before handing it to git, then `git commit -F
  $msgFile`. That file-bytes check — not "this approach should be
  fine" — is the thing to trust from now on; two different
  should-be-fine claims (mine, both times) turned out wrong before this
  one was actually verified against the raw bytes.
- **Resolved.** The `InstallationContext`-by-reference dangling bug
  (see "InstallationContext storage fix" above) is closed at the type
  level — every class that stores one now holds it by value, so no
  future call site can reintroduce it, unlike the ~50-call-site
  mechanical alternative that was considered and rejected. Neither this
  fix nor the survey-deadline fix added any new file to the over-300-line
  list above; both touched are small (the changed repository headers are
  all under 85 lines; `CertificateState.cpp` is still ~230 lines).
- `modules/certificates/ui/CertificateListWidget.cpp` grew again in step
  13, from 485 to **510 lines** — the new IO button row and the three
  extra constructor parameters. Still the single most over-guideline
  file in the project, now by a wider margin; accepted as shipped for
  the same reason as before (no seam left as clean as the ones already
  pulled out: `CertificateListActions`, `CertificateIoActions`). The one
  that does look real now: the row-rendering logic (`fillRow()` and the
  column-filling code around it) is a plausible further split, the same
  shape as the actions classes already extracted. Worth a dedicated pass
  before this file grows again, rather than folding it into a future
  step's own changes.
- Step 13's own new files mostly landed well clear of the guideline
  (`CertificateCsvExporter.cpp` 104 lines, `CertificateCsvFileChecks.cpp`
  74, `CertificateCsvValues.cpp` 75, `CertificateIoActions.cpp` 184,
  `CertificateImportPreviewDialog.cpp` 174) — two were split before
  being committed to stay under it (`CertificateCsvFormat.cpp` 286,
  `CertificateCsvImporter.cpp` 297, both noted above). No new size debt
  from this step beyond `CertificateListWidget.cpp`'s continued growth.
- ~~`core/TransactionScope::commit()` clears its own "transaction open"
  flag before calling the underlying `QSqlDatabase::commit()`~~ —
  **resolved by the housekeeping round (§6).** The flag is now cleared
  only once the commit has succeeded, so a failed commit leaves the
  destructor able to roll back.
- **Resolved by the usability fixes round.** `CertificateListActions.cpp`,
  over the guideline since step 12 (320 â 306 â 319 across the steps
  above), is back under it at **224 lines** — `CertificateDeleteActions`
  was split out of it for this round's own reasons (plural confirmation,
  a best-effort loop, a combined summary), not specifically to fix the
  size debt, but it did. `CertificateListWidget.cpp` grew again instead,
  510 â **554 lines**, for the header-settings wiring and the
  `ExtendedSelection` change — still the single most over-guideline file
  in the project, now by the widest margin yet. The row-rendering split
  flagged as a plausible next step after step 13 (`fillRow()` and the
  column-filling code around it) remains the most real seam, and is now
  more worth doing than it was last round, not less. `CertificateCsvFormat.cpp`
  (302) and `CertificateCsvImporter.cpp` (311) were untouched by this
  round's changes to either file's structure — same counts as step 13
  left them, confirmed directly, not re-split.
- **Added by the "latest survey counts" round.** Two test files are over
  the guideline, both already over it before this round touched them:
  `tests/modules/certificates/tst_CertificateStateSurvey.cpp` 316 â
  **426 lines** (three new cases plus the renamed one) and
  `tst_CertificateCsvImportSurveys.cpp` 417 â **429** (one rewritten
  case). Unlike the repository and widget files above, these have an
  obvious seam and no one-class-per-file conflict: the five matching-order
  cases — `theLatestSurveyCoversEveryAnniversaryBeforeIt`, the V TRE
  case, the late-note case, the trade-off case and
  `anEndorsementBeforeTheFirstWindowOpensSatisfiesNothing` — are a
  self-contained group and would make a `tst_CertificateStateSurveyMatching`
  of about 180 lines, leaving the original around 250. Not done in this
  round, which was a behaviour fix; a candidate for the housekeeping round
  that `roadmap-and-pending.md` already schedules before step 15.
  `SurveySchedule.cpp` itself went 178 â 200 lines and is fine.
- **Updated by the housekeeping round — the file-size picture as it now
  stands.** `housekeeping-round-spec.md` applied §9's helper-class rule to
  the two worst offenders, and both came down a long way without being
  split across files:
  - `core/VesselRepository.cpp` **557 â 430** (307 code).
    `VesselImoNumberCheck` and `VesselArchiveWriter` are out, both in
    `core/`, both used only by this repository. Still over, and stopping
    there: what is left is the eight CRUD methods and the row mapping,
    and the only other separable piece — the positional column list and
    `vesselFromRow()` — must not cross a file boundary from the queries
    that read it in step.
  - `modules/certificates/ui/CertificateListWidget.cpp` **554 â 379**
    (244 code), after `CertificateRowRenderer` (`ui/`) and
    `CertificateListRows` (`service/`). Still over; the remaining bulk is
    one 125-line constructor, and a class that only calls `addWidget()`
    on ten things handed to it is not a boundary worth having.
  - `tests/â¦/tst_CertificateStateSurvey.cpp` **426 â 285**, with
    `tst_CertificateStateSurveyMatching.cpp` (165) taking the five
    matching cases. Resolved.
  - `tests/â¦/tst_CertificateCsvImportSurveys.cpp` **430, unchanged and
    left alone** — nine cases over one 66-line fixture, so every cut
    either duplicates the fixture or needs a new shared support header.
    Reported rather than forced, per that spec's §1 and §4.
  - `core/VesselAttachmentRoots.cpp` **330 â 342** and
    `app/MainWindow.cpp` **322 â 323**: both were already over before
    this round, and each grew by the least that would do the job
    (`configuredRoot()`, and one include). Not split — the round's brief
    named specific files, and the only remaining candidate in the project
    with an obvious seam is the certificate list's constructor.
  - Untouched and still over, unchanged since earlier rounds:
    `CertificateRepository.cpp` (~310),
    `tst_CertificateRepositoryValidation.cpp` (~301), `ManagedFileStore`
    (424), `EndorsementRepository` (414).
- **Noted by the housekeeping round, not acted on:**
  `CertificateAlertProvider` and the new `CertificateListRows` gather the
  same thing — each certificate's endorsements, its active extension, the
  alert thresholds, then `computeCertificateState()` — one over the fleet
  and one over a single vessel, and comments in both say the two have to
  agree or the badge and the list will disagree about the same
  certificate. Now that the list's half is a service class, having the
  provider use it is the obvious next move. Left for its own round: it
  changes what the badge counts if the two loops turn out to differ
  anywhere, which is not a housekeeping change.
- **Added by step 15.** `app/MainWindow.cpp` **322 â 340 lines**, already
  over the guideline before this round and up by `showStartupNotice()`
  and two constructor parameters. Not split: the file is a shell — a
  sidebar, a stack, a toolbar selector and the alert wiring — and the only
  separable piece is the sidebar construction, which is what the
  constructor is for. Watch it; it has now grown in two rounds running.
  Every file step 15 added is well under the guideline (largest:
  `BackupFileInspector.cpp` 276, `DatabaseBackupSettings.cpp` 272).
- **Noted by step 15, not acted on:** `ManagedFileStore::rootPath()` and
  `main()`'s new `dataFolder()` both derive the data folder from
  `Database::defaultFilePath()`. That is one source of truth reached from
  two places, which is right, but a third would be worth stopping: if
  anything else ever needs it, it should ask one of these rather than
  compute it again. `CLAUDE.md` §10.1 is what makes this worth a line here
  at all.
- **Updated by the category-tabs round.** Two more entries, both reported
  rather than forced:
  - `modules/certificates/ui/CertificateListWidget.cpp` **379 â 416**
    (259 code). The tab bar is in its own `CertificateCategoryTabs` class,
    as that spec's §4 asked; what grew is the wiring that has to be in the
    widget — the member, its construction, a layout line, the
    selection-changed connection, two more arguments to `build()` and the
    rewritten `setNeedsAttentionFilter()`. The remaining bulk is still the
    one 125-line constructor, and the argument against splitting that has
    not changed. It has now grown in three rounds running, which is the
    thing to watch.
  - `tests/modules/certificates/tst_CertificateListRows.cpp` **367**
    (255 code), new this round and over on arrival. Already down from 379
    by extracting a `Source` fixture struct, which was necessary rather
    than tidy: `CertificateListRows` holds references to four
    repositories, so they need somewhere that outlives it. What is left is
    twelve genuinely distinct cases, and the only cut available would be by
    topic — counts in one file, colours in another — which separates things
    that are computed in one pass and read together.
- **Added by Document Management step 1.** Two files over the guideline,
  both already reduced once and both reported rather than forced further:
  - `modules/documents/data/DocumentRepository.cpp` **415** (310 code), down
    from 558 as first written. `DocumentAccessRules` and
    `DocumentVersionStore` came out of it, both in the same layer and used
    only by it. What is left is the eight CRUD methods and the row mapping,
    which is the class — the same place `VesselRepository.cpp` ended up, for
    the same reason.
  - `modules/documents/ui/DocumentActions.cpp` **306**, six over, down from
    310 by giving its five handlers one `selectedDocument()` instead of the
    same six lines four times. Nothing else in it is separable without
    splitting five sibling actions across two files.

---

## Architecture decision: no `certificate_type` table

Reached while designing what was going to be step 5. The original plan (and
the original `certificate-control-spec.md` §5) had a shared `certificate_type`
catalogue — survey rules (`requires_annual_survey`, `intermediate_mode`,
etc.) looked up from a fixed set of types, seeded on install.

Rejected, on the developer's correction: different vessels can legitimately
need different rules for what looks like "the same" certificate — a
short-term certificate on one ship, a full-term one on another, issued by
different authorities. Nothing about a certificate's rules is safe to assume
is shared. There is also no reliable way for this project to seed an
accurate catalogue against the IMO Compendium on the developer's behalf —
attempting one surfaced a real ambiguity in the source list (`certificate-control-spec.md`
§2 lists both "ISPP" and "Sewage" as if they were different statutory
certificates; they may be the same one) that's exactly the kind of mistake a
seeded, hard-to-correct migration should not be allowed to bake in.

Resolved by removing `certificate_type` entirely. Every certificate now
carries its own `name`, `category`, and survey-rule fields directly,
entered by whoever adds it. This also resolved the "no expiry" question
(some certificates, a Tonnage Certificate typically, never expire and have
no survey requirement at all) — `expiry_date` is simply nullable on
`certificate`, with `computeCertificateState()` returning `Valid`/`NotRequired`
immediately when it's null, and rejecting a null expiry paired with either
survey flag as invalid input, since there's no anniversary to schedule
against without an expiry date.

Consequence for the build order: what was step 5 ("Certificate type
catalogue + seed data") is gone. Step 5 is now Certificate CRUD directly
— what used to be step 6 — and every step after it shifted up by one.
`CLAUDE.md` §5 and §11, and `certificate-control-spec.md` §3.4, §4, and §5,
were all updated to match.

## Next step

**Document Management, step 6 — Word import: a `.docx` split into sections by
its headings.** Steps 1, 2, 3, 3b, 3c, 4, the follow-ups round, step 5 and
its fixes round are in: the library of folders and documents, the page tree, the editor,
draft â publish, history, comparison, restore, attachments, search, File
documents, the standard vessel folder structure, the discoverability round,
the document control register — numbers, owners, change types and effective
dates, status, superseded marks, archive, review dates and alerts, the
register with filters and CSV, applies-to, Rev 0 and the three editable lists
— the follow-ups round after the developer looked at step 4 on screen, and
the editor and library redesign: no edit mode and drafts that save
themselves, an icon toolbar with a contextual table bar, computed section
numbers, Warning/Caution/Note boxes, pictures that resize and move, the "On
this page" outline, the library filter and drag-and-drop, and Delete for an
unused list entry — and then the fixes round after the developer ran it:
eight bugs, heading numbers in the text, one word for one thing, a
Documents tab in Settings, and the tidy-up that took five of six oversized
files back under the line.

**Word import and printing now come before sign-in.** The developer asked for
that in `docs/documents-editor-redesign-spec.md` §12: a manual that exists as
a `.docx` has to get into the program before who-signs-what is worth
building. `CLAUDE.md` §11 carries the new order — 6 Word import, 7 printed
output, 8 people & sign-in + approval, 9 office â vessel distribution,
10 forms/checklists/records, 11 audit reports & dashboard; later, links
between pages, templates and flowcharts in the editor.

No spec for step 6 yet — bring it up in chat first, the same way every step
in this project has gone. Two things worth settling there. A `.docx` is a ZIP
of XML, and Qt can read neither on its own, so step 6 needs either a
third-party dependency (`CLAUDE.md` §2 says ask first) or a reader written
here against the part of the format that matters. And the import has to
decide where a heading ends and a section begins: §4's numbering is already
computed from heading levels, so the shape the editor expects is known.

Steps 2, 3, 3b, 3c, 4, 5, the follow-ups round, both halves of the layout
round and the file-only-change fix are all waiting on the developer's
on-screen checks. Step 5's are the largest batch yet, and nearly all of it is
what a pair of eyes has to judge: the toolbar's icons and its `Â»` overflow,
the section numbers, the three boxes, picture handles and alignment, the
outline, the library filter and drag-and-drop, and the one behaviour that
started it — typing in a section, clicking another, and finding the words
still there.
Step 3b still has two storage decisions in its entry above to confirm or
overrule, the standard folder structure's table and its seeded default being
the one most likely to want changing. Step 4 has one worth a look on screen:
**the vessel types list is seeded once and never again**, so whatever the
office does to it at first start is what it keeps — and each vessel's
**Vessel type** has to be filled in by hand once, in the vessel form, before
"applies to every chemical tanker" can mean anything.

What is already in place for step 8, when identity does arrive. Every row in
the database has recorded `created_by` and `updated_by` since step 2 of
Certificate Control (`CLAUDE.md` §6.5), which is the audit trail it needs and
does not have to invent — what is missing is only a real name in those columns
instead of the node id. `DocumentStatus` already has Draft, Published and
Archived, and §3.3 of the register spec says in so many words that Under
Review and Approved arrive there: they are two more values of the same
computed answer, which is why status was made a domain function with no
storage behind it. And `lookup_item` is the obvious home for whatever short
list of roles or positions it wants, by writing rows under a new `list_key`
rather than a migration — `LookupReferences` from step 5 §9.1 is how Delete
will know whether such an entry is still in use.

The one decision to take early there is **whether signing in guards anything
in that step**. `CLAUDE.md` §11 is explicit that role-based access control
comes last and that nothing should be designed around roles now — so step 8
is identity and an approval state, not permissions. Keeping those apart is
what lets the module go on working while sign-in is half built.

The other thing to keep in view is that **the comparison from step 2 is what
step 7 prints.**
`DocumentDiff` returns what changed and nothing about how to show it, so the
change bars, the Record of Revisions and the List of Effective Pages all
have their answer already; `DocumentDiffRenderer` paints it for the screen
and step 7 replaces that one file rather than writing a second comparison.
The Record of Revisions is already on screen from the same reader the
printed one will use, and the register's CSV export is the same data the
printed register will lay out. Step 5's computed section numbers are what the
printed page headers and the List of Effective Pages will carry.

Also worth remembering why manuals are written in the program at all:
printing chosen pages of an *uploaded* PDF needs a renderer, and Qt PDF
cannot be built with MinGW, which is this project's Windows compiler. A
manual the program lays out itself knows which pages a changed section falls
on.

Carried over, unchanged by this round and listed with reasons in
`docs/roadmap-and-pending.md`: the audit trail viewer; ship-to-shore sync
and role-based access control (deliberately last); and making the sidebar
badge share `CertificateListRows`. Files over the ~300-line guideline are
listed in the step 5 entry above, with which of them this round touched, how
far each moved, and where the next split goes.

The developer's own pending items are on that page too: the work laptop's
setup-time restore, two V TRE CSV rows whose survey date is before the
certificate's issue date, and the old `Documents/` folder, whose files can
be deleted by hand — the program no longer knows about them.

Full build order is in `CLAUDE.md` §11.
