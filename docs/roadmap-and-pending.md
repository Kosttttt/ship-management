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
Rev 0, three editable lists (`docs/document-control-register-spec.md`).

The build order from here (`CLAUDE.md` §11):

- **5 people & sign-in + approval workflow** — who you are, Under Review
  and Approved. Identity arrives here; roles and permissions stay last.
- **6 printed output** — PDF / `.odt`, change bars, Record of Revisions,
  List of Effective Pages, "Print changed pages", and the printed register.
- **7 office → vessel distribution & acknowledgement** — packages, the
  master's receipt, and the first use of "applies to" and the effective
  date to decide what goes where.
- **8 forms, checklists & records.**
- **9 audit reports & dashboard.**
- **Links between pages + templates** — after 7, unless the developer asks
  sooner.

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

## Certificate Control — complete ✅

Tagged `certificate-control-v1.0`, patched as `certificate-control-v1.0.1`
(`dd51c8f`): the term is now counted to the nearest year, so a certificate
a few days short of whole years no longer loses its first anniversary
(found by the developer on the V TRE S.M.C. and DOC). Everything in `CLAUDE.md` §11's build
order is done, except step 14 (Reports), which the developer dropped:
the one-vessel PDF from step 13 is enough.

The close-out, in order: "latest annual survey counts" (`6861d24`),
housekeeping (`05016eb`), database backup & restore (`d702988`, `433d1b4`),
category tabs (`0fff375`, red dot `60a5c41`). All checked on screen by the
developer.

## Carried over — not part of any module yet

Decided, not forgotten:
- **Audit trail viewer** — deferred out of step 15.
- **Ship-to-shore sync** and **role-based access control** — cross-module,
  deliberately later (`CLAUDE.md` §11).
- **`--data-dir` startup argument** — would let a manual check run against
  a throwaway database. Not needed so far.
- **Reports beyond the one-vessel PDF** (fleet overview, print preview,
  certificate history) — unscheduled; added to `CertificateReportBuilder`
  if a real need appears.
- **Badge and list share one calculation.** `CertificateAlertProvider` and
  `CertificateListRows` gather the same data separately; making the badge
  use `CertificateListRows` is the obvious next move, left out because it
  could change what the badge counts.

Code size, to tidy when that code is next touched (`CLAUDE.md` §9). Measured
after the step 4 follow-ups:
- `VesselRepository.cpp` (435) — grew by five lines in step 4 for
  `vessel_type_id`, which is one column's worth of read, insert and update.
  §8 of that spec asked for it not to grow further than it had to.
- **Two screens went over in the follow-ups round and are the next ones to
  split:** `DocumentsWidget.cpp` (298 → **318**), which gained §5's "open the
  new section for editing" connection and §6's `showReviewsDue()`, and
  `DocumentLibraryTree.cpp` (277 → **315**), which gained §5's pending-open
  record-and-flush. Both are wiring rather than rules, so the seam when they
  are next touched is the wiring: a `DocumentsWidgetWiring` for the first,
  and for the second either a small pending-open helper or moving that flow
  up into the screen.
- `ManagedFileStore.cpp` (424), `CertificateListWidget.cpp` (416),
  `CertificateRepository.cpp` (413), `EndorsementRepository.cpp` (401),
  `VesselAttachmentRoots.cpp` (342), `MainWindow.cpp` (332),
  `CertificateCsvImporter.cpp` (311), `DocumentAttachmentRepository.cpp`
  (310), `DocumentPageRepository.cpp` (305),
  `DocumentAttachmentActions.cpp` (303), `CertificateCsvFormat.cpp` (302).
  Of these only `MainWindow.cpp` was touched in the follow-ups round, and it
  came out the same length: the certificates `qobject_cast` moved into
  `app/AttentionNavigation` and took the documents one with it.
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
