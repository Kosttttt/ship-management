# Roadmap and pending items

A single-page "where are we" view, distilled from `CLAUDE.md` §11 and
`docs/PROJECT-STATUS.md`'s running log. Those two remain the full record —
this is the short version to orient a new session quickly.

## Now: Document Management — a simple Confluence

Spec `docs/document-management-spec.md` (version 2.0). The developer saw
the first step 1 — a table of uploaded files, built in `47179f5` — and
decided the module should work like Confluence instead: spaces, a page
tree, pages read and edited in place, history. That library is removed.

Done: 1 spaces + page tree + editor + draft/publish ✅; 2 history +
compare ✅; 3 attachments + search ✅ (plus the unpublished-changes fix and
the new Confluence-like layout, `406ecbb`, `e67ca4c`); **3b the library** ✅
— Company and per-vessel libraries, folders, documents of three kinds
(Manual / Collection / File), standard vessel folders, the three-column
screen (`docs/document-library-spec.md`, `fe12ae2`); **3c
discoverability** ✅ — a toolbar above the tree, icons and a Manual's own
words, a middle column that offers the next step, side panels that cannot
get lost, a checked copy of the database before any migration
(`docs/documents-discoverability-spec.md`, `7d5a4e7`); **4 the document
control register** ✅ — document numbers, owner departments, change type
and effective date on every revision, status, superseded marks, archive,
review dates and alerts, the register with filters and CSV, applies-to,
Rev 0, three editable lists (`docs/document-control-register-spec.md`);
**4b the follow-ups after the on-screen check** ✅ — the shared `src/widgets/`
library, a window that fits the screen, Settings in tabs, Save and Cancel
in the header while editing, a new Manual that starts with a section to
write in, an attention line in each module's own words
(`docs/step4-followups-spec.md`); **5 the editor and library redesign** ✅
— no edit mode and drafts that save themselves, an icon toolbar with a
contextual table bar, computed section numbers, Warning/Caution/Note
boxes, pictures that resize and move, the "On this page" outline, the
library filter and drag-and-drop, and Delete for an unused list entry
(`docs/documents-editor-redesign-spec.md`).

The build order from here (`CLAUDE.md` §11):

- **6 Word import** — a `.docx` split into sections by its headings. A
  `.docx` is a ZIP of XML and Qt reads neither, so this one starts with a
  decision: a third-party dependency (`CLAUDE.md` §2 — ask first) or a
  reader written here against the part of the format that matters.
- **7 printed output** — PDF and direct print; company logo, header and
  footer (manual name and number, revision, date of issue, page x of y);
  Record of Revisions; List of Effective Pages; change bars.
- **8 people & sign-in + approval workflow** — who you are, Under Review
  and Approved. Identity arrives here; roles and permissions stay last.
- **9 office → vessel distribution & acknowledgement** — packages, the
  master's receipt, and the first use of "applies to" and the effective
  date to decide what goes where.
- **10 forms, checklists & records.**
- **11 audit reports & dashboard.**
- **Later: links between pages, templates, flowcharts in the editor.**

Word import and printing moved ahead of sign-in because the developer asked
for them in that order (`docs/documents-editor-redesign-spec.md` §12): a
manual that exists as a `.docx` has to get into the program before
who-signs-what is worth building.

Two kinds of space: **Manual** spaces publish a whole-manual revision
("SMS Manual Rev 8"); **Collection** spaces (circulars, forms, each
vessel's own space) publish page by page.

Worth remembering why manuals are written *in* the program: Qt's PDF
module can't be built with MinGW, so the program can't print chosen pages
of an uploaded PDF — but it can print any page it lays out itself.

## Shared code the Documents module changed

Listed here because the Certificates chat shares these files and would
otherwise meet them as a surprise.

- **A checked copy of the database before any migration** (step 3c):
  `core/PreMigrationBackup`, called from `core/MigrationRunner`. Every
  start-up that has migrations to run now copies the database first, opens
  the copy and reads a row out of it, and refuses to migrate if that fails.
  Nothing else has to ask for it.
- **`lookup_item`** (step 4, migration 017): one core table for the short
  editable lists — vessel types, document owner departments, document
  change types — read and written through `core/LookupItemRepository`, with
  `widgets/LookupListEditor` as the five-button editor and
  `core/LookupListDefaults.h` as the seeds. `list_key` is free text, so a
  later module adds a list of its own by writing rows rather than a
  migration. Office only: a vessel installation reads the lists and is
  refused every write in the repository.
- **`vessel.vessel_type_id`** (migration 017) → `lookup_item`, nullable and
  NULL on every vessel that already exists. `Vessel::vesselTypeId` is read
  and written by `VesselRepository`, and `VesselEditForm` offers it as an
  optional **Vessel type** drop-down.
- **Settings → Vessel types** (`app/VesselTypeSettings`): a new section of
  the Settings page, now the third of four tabs, editing that list. Office
  only.
- **`src/widgets/` and the `ShipWidgets` library** (step 4 follow-ups §1):
  shared **UI-layer** pieces used by the shell and by any module — no
  business rules, no SQL. It links `ShipCore` and `Qt6::Widgets` and nothing
  else, and `ShipApp` and `ShipDocuments` link it; `ShipCertificates` may
  when it needs to. It exists because step 4 had to put a 261-line widget
  into `core/` as a header-only file for want of anywhere else, and core has
  no screens. `LookupListEditor` is its first and so far only tenant;
  `CLAUDE.md` §8 now lists the folder.
- **Settings is four tabs** (§3): `app/SettingsPage` is a `QTabWidget` host —
  Alerts, Attachment folders, Vessel types, Database backup — each tab its
  own page inside a `QScrollArea`, and the last tab used is remembered. The
  Alerts thresholds moved out into `app/AlertThresholdSettings` with their
  own Save and Discard changes. **A later module that needs settings adds a
  tab and nothing else moves.** The status-bar backup link opens the
  Database backup tab directly.
- **`AlertProvider::itemNoun(int)`** (§6): every alert provider now names
  its own items — "1 certificate" / "93 certificates", "1 document review" /
  "2 document reviews" — and the attention line joins those words instead of
  calling every count a certificate, which is what it did while certificates
  were the only module. Pure virtual, so a new provider cannot forget.
  `AttentionCounts::sweep()` collects one phrase per provider;
  `app/AttentionNavigation` holds the one `qobject_cast` per module that
  decides what a View press shows.
- **`widgets/IconToolbar`** (step 5 §3): a row of icon buttons in named
  groups that folds whatever does not fit into a `»` menu rather than
  clipping it, with `layOutFor(int availableWidth)` so a test can ask for a
  narrow bar without a window — a widget that has never been shown gets no
  resize event, which is how the first version of that test passed while
  measuring nothing. `widgets/TableGridPicker` (the 8×8 "drag out a table
  size" grid) went in beside it. Both are the documents editor's today and
  any module's tomorrow; they are why `src/widgets/` exists.
- **`core/LookupReferences`** (step 5 §9.1): how "is this list entry still
  in use?" is answered across modules without core including a module's
  header, which `CLAUDE.md` §5 forbids. Each owner declares its own column
  into a shared registry — core declares `vessel.vessel_type_id` in its own
  constructor, the documents module its four in `DocumentsModule`'s — and
  `LookupItemRepository::isInUse()` asks every declared column. **A module
  that adds a `list_key` must declare the column that points at it**, or
  Delete will offer to remove a row its own data depends on. The queries
  deliberately ignore `is_deleted`: a soft-deleted document still names its
  department, and undeleting it must not find the department gone.
- **`LookupListEditor` has a Delete button** (step 5 §9.1): enabled only
  when the chosen entry is in use nowhere. A query that fails leaves it
  disabled, because a Delete offered on a guess is worse than no Delete.

- **`IModule::createSettingsPage(QWidget*)`** (editor fixes §3.5): a new
  non-pure virtual on `IModule`, returning `nullptr` by default, so **a
  module adds its own Settings tab and nothing in the shell changes**.
  `SettingsPage` takes the module list, asks each one after the four core
  tabs, and names the tab after the module (`displayName()`, objectName
  `<id>SettingsTab`). The documents module returns `DocumentListsPanel`,
  which is the two editable lists that used to be reachable only from a
  dialog behind the library toolbar — the developer looked for them in
  Settings and they were not there. A module that wants no tab overrides
  nothing. The four core tabs and their order are unchanged.
- **The house date format** (editor fixes §2.4): `core/HouseDate` holds the
  one pattern — `dd MMM yyyy`, always `QLocale::c()` — and
  `widgets/HouseDateEdit::apply(QDateEdit*)` puts it on a date field, locale
  included. `QDate::toString()` and `QDateEdit` take `MMM` from
  `QLocale::system()`, so on this machine the publish dialog read
  "11 гру 2026" on an otherwise English screen. `tst_HouseDateFormat` sweeps
  every source file and fails on a new `MMM` pattern or a bare
  `QDateEdit::setDisplayFormat`, so the next screen cannot reintroduce it.
- **`--data-dir <folder>`** (editor fixes §1): `app/DataDirectoryOption`,
  called from `main.cpp` before logging starts and before the database is
  opened, with `Database::setFolderOverride()` as the hook in core. It moves
  the database, the log folder and all five settings holders into one
  throwaway folder and marks the title bar, so a manual check cannot touch
  the real installation (`CLAUDE.md` §10.1, which now names it as **the**
  way to run the app for a look). A malformed option refuses to start rather
  than falling back to the real folder. `tst_DataDirectoryOption` reads the
  source to check that a settings holder added later is redirected too.

- **`document_page_draft_snapshot` does not synchronise, and the sync step
  must know it** (polish round §1, migration 019). It holds the last five
  copies of a page's *unpublished* draft, so that pasting over a section and
  clicking away can be undone. It is the one place in the program allowed a
  real `DELETE` — `CLAUDE.md` §6 rule 4 now says so, with the developer's
  decision of 15 Dec 2026 and both reasons.

  For step 9, when office → vessel packages are built: **leave this table
  out of every package, in both directions.** These rows are local working
  copies of work nobody has published. Sending them would put one person's
  half-finished paragraph on the other side's screen as something to
  restore, and the rolling delete of the sixth copy would be a deletion the
  other side never learns about — which is the whole reason §6 rule 4 exists
  in the first place. The record of what a document *said* is
  `document_page_revision`, which is immutable, soft-deleted and does
  replicate.

## Shared code the Certificates module changed

The mirror of the list above, and here for the same reason: the Documents
chat shares these files and would otherwise meet them as a surprise. All
three arrived in the v1.1 update round
(`docs/certificate-updates-spec.md`, Part A).

- **Dates are typed as `dd/MM/yyyy`, everywhere** (§4). `core/HouseDate`
  now holds two patterns, not one: `dateFormat()` — `dd MMM yyyy` — is what
  a reader sees and has not changed, and the new `entryFormat()` —
  `dd/MM/yyyy` — is what a date field accepts. `widgets/HouseDateEdit::apply()`
  puts the entry format on the field, so **every date field in every
  module changed at once**, the documents publish dialog included. The
  developer's complaint was that a field reading `11 Dec 2026` cannot be
  typed into: the month is three letters and the keyboard offers digits.
  `apply()` also installs a small event filter so `/`, `.`, `-`, space and
  `,` all step to the next part. That filter exists because of a real Qt
  defect, proved with a probe before it was written: with the format's own
  separator, typing `16/12/2026` gave **16 Jan 2000**, because Qt steps a
  section that the finished day has already stepped and the `12` lands in
  the year. `16122026` and `16.12.2026` were fine. The filter tracks which
  section the last digit was in and only steps when the digits have not
  stepped already. A date field added later needs no thought: call
  `HouseDateEdit::apply()` as before.
- **`AlertThresholds` has a fourth number, and the Alerts tab a fourth row**
  (§3, migration 020). `app_setting.survey_closing_days`, default **30**,
  bounded at 1–365 and never more than Due Soon. It is read into
  `AlertThresholds::surveyClosingDays` and edited in
  `app/AlertThresholdSettings`. It answers a different question from the
  other three — they are about an expiry date approaching, this one is about
  a survey window shutting — so it is deliberately **not** part of their
  strictly-increasing chain. A module that reads `AppSetting` gets the new
  field for free; one that writes the row must carry it, or
  `AppSettingRepository::update()` refuses the save.
- **Migration 020** is the only schema change of the round, and it touches a
  core table (`app_setting`), not a certificates one. SQLite's
  `ALTER TABLE … ADD COLUMN` accepts only a column-level `CHECK`, so the
  database enforces "more than zero" and the repository enforces "not more
  than Due Soon".

Two other things the round changed inside the module, listed because they
are the kind of thing another module copies:
- **`needsAttention(state, thresholds, today)`** — one domain function, in
  `modules/certificates/domain/CertificateAttention.h`, that the ⚠ filter, the
  category tallies and `CertificateAlertProvider` all call. Before this
  round each of the three decided for itself, which is why the badge and the
  list could disagree.
- **Blank cells sort to the bottom in both directions**
  (`modules/certificates/ui/BlankSorting.h`, used by `DateItem` and the new
  `NumberItem`). A `QTableWidget` reverses `operator<` for a descending
  sort, so a comparison that does not know the direction cannot keep
  anything at one end; `BlankSorting::blankLast()` is the one place that
  looks the direction up. "Does not expire" and an empty Days Left are
  neither the smallest value nor the largest, and belong out of the way
  either way round.

## Certificate Control — complete ✅

Tagged `certificate-control-v1.0`, patched as `certificate-control-v1.0.1`
(`dd51c8f`): the term is now counted to the nearest year, so a certificate
a few days short of whole years no longer loses its first anniversary
(found by the developer on the V TRE S.M.C. and DOC). Everything in `CLAUDE.md` §11's build
order is done, except step 14 (Reports), which the developer dropped:
the one-vessel PDF from step 13 is enough.

**Part A of the v1.1 update round is in** (`docs/certificate-updates-spec.md`
§1–§5): a search box, a Status / Document / Sort-by filter row with
"Showing x of y" and an empty state that offers Clear filters, one
`needsAttention()` that the list, the category tabs and the sidebar badge all
share, the "Survey window closing" threshold (migration 020) that keeps an
open survey window out of the attention line until its last 30 days, dates
typed as `dd/MM/yyyy` everywhere, and an Attached column. **Part B (§6–§8) is
not started**: "no issue date", the short-term certificate's own document, and
merging several files into one PDF.

The close-out, in order: "latest annual survey counts" (`6861d24`),
housekeeping (`05016eb`), database backup & restore (`d702988`, `433d1b4`),
category tabs (`0fff375`, red dot `60a5c41`). All checked on screen by the
developer.

## Carried over — not part of any module yet

Decided, not forgotten:
- **Audit trail viewer** — deferred out of step 15.
- **Ship-to-shore sync** and **role-based access control** — cross-module,
  deliberately later (`CLAUDE.md` §11).
- **Reports beyond the one-vessel PDF** (fleet overview, print preview,
  certificate history) — unscheduled; added to `CertificateReportBuilder`
  if a real need appears.
- ~~**Badge and list share one calculation.**~~ **Done** in the v1.1 update
  round (`docs/certificate-updates-spec.md` §3). `CertificateAlertProvider`
  now counts *through* `CertificateListRows` with
  `CertificateStatusFilter::NeedsAttention`, so the badge and the ⚠ filter
  are the same call and cannot drift apart. What it was left out for did
  happen: the badge counts fewer things than it used to, because the same
  round stopped an open survey window from counting until its last 30 days.
  That was the point of the round, not a side effect.
- **A certificate's attachment history** (v1.1 §5) — a small window listing
  every document that certificate has had: attached on, replaced on, and
  Open for the archived copies. The dates are already there, in the
  soft-deleted `certificate_attachment` rows, which is why this is cheap
  enough to be worth remembering. **Check first that an archived row can
  still find its file**: `archive-on-replace` moves the file, and nothing
  has yet read a soft-deleted row's `relative_path` back.



Code size, to tidy when that code is next touched (`CLAUDE.md` §9). Measured
after step 5:
- `VesselRepository.cpp` (435) — grew by five lines in step 4 for
  `vessel_type_id`, which is one column's worth of read, insert and update.
  §8 of that spec asked for it not to grow further than it had to.
- **The six files step 5 left over the line were split in the fixes round**
  (editor fixes §4), and five came down past it. Measured after that round:

  | File | Before | After | Taken out |
  |---|---|---|---|
  | `LookupItemRepository.cpp` | 343 | **272** | `core/LookupItemWrites` |
  | `DocumentLibraryTreeBuilder.cpp` | 336 | **300** | `DocumentLibraryContents` |
  | `DocumentPictureTools.cpp` | 322 | **233** | `DocumentPictureDrag` |
  | `DocumentRichEdit.cpp` | 363 | **264** | `DocumentImagePaste`, `StoredImageDocument` |
  | `DocumentPageView.cpp` | 338 | **309** | `DocumentPageStack` |
  | `DocumentsWidget.cpp` | 372 | **271** | `DocumentPageWiring`, `DocumentFileWiring` |
  | `DocumentLibraryTree.cpp` | 370 | **321** | `DocumentLibraryReader`; the drop rules into `DocumentLibraryDrops` |

  Two seams are not the ones step 5 predicted, and the reasons are worth
  keeping. **There is no `DocumentsWidgetWiring`:** `DocumentAttachmentWiring`
  already existed, so the screen now has three small wiring classes, one per
  view of the middle column, each given the few pieces it joins — which is
  why none of `DocumentsWidget`'s privates had to become public, the thing
  step 5 feared. And **`DocumentLibraryDrops` now installs its own rules on
  the tree**, because thirty lines of drop lambdas in the tree's constructor
  were that class's subject written in another class's file.

- **`DocumentLibraryTree.cpp`: 321 → 312**, by the responsibility pass the
  polish round asked for (`documents-polish-before-import-spec.md` §5).
  The entry above said "if it grows again, the piece to move is the
  pending-open flow" — that is exactly what moved, along with the rest of
  the selection, into **`DocumentLibrarySelection`**: which row is current,
  what the screen was last told it is showing, the row Qt drops while
  laying out a rebuilt tree, and the create-then-open handshake. The
  earlier entry's worry — that cutting it needed `m_documentId` and
  `reload()` handed back in — turned out to be about the wrong seam: the
  selection does not need either, because "which document does this row
  belong to" is a property of the row and is now
  `DocumentLibraryNode::owningDocumentId()`.

  The remaining 312 is the constructor — the list of what this screen is
  made of — plus small delegating methods. Splitting composition for the
  count is the line-count trim §5 asked for instead of, so it is reported
  rather than forced. If it grows again, the piece to look at is
  `contextForSelection()` and the right-click handler together.
- **Three files were split in step 5 for this rule alone**, and two came
  down past it: `DocumentPictureActions` out of `DocumentPictureTools`,
  `DocumentInsertActions` out of `DocumentEditorToolbar` (375 → **276**), and
  `DocumentPageSaveGuard` out of `DocumentPageView` (365 → **316**). Each
  header says why, so the next reader does not have to guess at the seam.
  `DocumentPictureTools.cpp` is **233** after the fixes round split it
  again, and `DocumentPageView.cpp` **309**.
- `ManagedFileStore.cpp` (424), `CertificateListWidget.cpp` (416),
  `CertificateRepository.cpp` (413), `EndorsementRepository.cpp` (401),
  `VesselAttachmentRoots.cpp` (342), `MainWindow.cpp` (332),
  `CertificateCsvImporter.cpp` (311), `DocumentAttachmentRepository.cpp`
  (310), `DocumentPageRepository.cpp` (305),
  `DocumentAttachmentActions.cpp` (308), `DocumentOverviewView.cpp` (307),
  `CertificateCsvFormat.cpp` (302). **None of these is documents-module
  work that step 5 or the fixes round went over**, and none was on that
  round's list; they are the standing debt, to tidy when next touched.
- Tests run longer than source by the house habit; the largest are
  `tst_CertificateAttachment.cpp` (711), `tst_DocumentDiscoverability.cpp`
  (682), `tst_ManagedFileStore.cpp` (635) and `tst_Alerts.cpp` (623).

Environment, low priority: no SQLite viewer installed (DB Browser for
SQLite suggested); Qt Creator's F5 doesn't stop on breakpoints (Ctrl+R
works).

## Your pending items

- **Check on screen after v1.0.1:** V TRE No. 14 (S.M.C.) intermediate
  window 30 Sep 2027 – 30 Mar 2029; No. 13 (DOC) annual window open since
  21 Sep 2026 — record this year's annual verification if it's done.
- **Documents step 1 on-screen check** (see the round's report).
- **Documents step 4 on-screen check.** Two things to do once, which nothing
  can do for you: look over the **Vessel types** list in Settings (it is
  seeded once and never again, so what you leave there is what you keep),
  and set each vessel's **Vessel type** in the vessel form — until a vessel
  has one, "applies to every chemical tanker" cannot match it.
- **Step 4 follow-ups on-screen check.** The five things the follow-ups
  round changed are all things you see rather than things a test can judge
  for you: Settings in four tabs with nothing squeezed, Save and Cancel in
  the header while editing a page, a new Manual arriving with "1 General"
  already open for typing, and the attention line reading
  "⚠ N certificates · N document reviews need attention".
- **Documents step 5 on-screen check** — the largest batch yet, and nearly
  all of it is what only a pair of eyes can judge: the toolbar's icons and
  its `»` overflow in a narrow window; the computed section numbers; the
  three boxes; a picture's handles, drag and alignment; the "On this page"
  outline; the library filter and dragging a section onto another; and the
  one behaviour that started the round — type in a section, click another
  section without pressing Save, come back, and the words are still there.
- **Delete the old `Documents` folder** from the removed version 1.0 by hand —
  the program no longer knows those files exist.

- **Work laptop:** set it up from a backup with the new
  `docs/machine-setup.md` (setup-time restore). Also the last on-screen check
  of step 15 that couldn't be done on this computer.
- **V TRE CSV, rows No. 19 and No. 39:** the annual-survey date is before
  the certificate's issue date, which the app refuses. Needs the correct
  survey date or the correct issue date — only the latest annual date is
  needed now. You can also simply fix them in the app directly.
- **V ALDO CSV:** clean, 214 rows, ready to import if not done already.
