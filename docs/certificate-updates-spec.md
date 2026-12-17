# Certificate Control — update round (v1.1)

Version 1.0 · 16 Dec 2026 · Certificates chat
Status: decided with the developer and ready to build, in **two rounds**: Part A, then Part B.

The developer asked for eight changes to the Certificates module after using
it for real. Each section below covers one of them, says what it means on
screen, and records the decision and the reason. Part A changes the list
screen and the date fields and needs no new table. Part B changes stored
data: a table rebuild, a new dependency, and moving files. Build Part A,
report, wait for the on-screen check, then build Part B.

| # | Developer's words (short) | Section | Round |
|---|---|---|---|
| 1 | Search bar, search in the table | §1 | A |
| 8 | Sort/filter: due soon, with/without attachments, issue date, expiry date… | §2 | A |
| 6 | Take survey windows out of the attention list; keep the highlight | §3 | A |
| 3 | Dates in edit windows hard to type; want dd/mm/yyyy | §4 | A |
| 4 | Date an attachment was added, for tracking | §5 | A |
| 7 | "No issue date" tick, like "no expiry date" | §6 | B |
| 2 | Short-term document doesn't replace the original on screen; not archived when the problem is solved | §7 | B |
| 5 | Merge files when several are chosen at attach | §8 | B |

Shared code is touched in both rounds (§4 `widgets/HouseDateEdit`, §3 the
Alerts tab, §8 a new dependency). The Documents module shares those files,
so **each one goes into the "Shared code the Documents module changed" list
in `docs/roadmap-and-pending.md`**, under a new heading "Shared code the
Certificates module changed". Re-read the roadmap just before editing it,
because the Documents chat edits it too.

---

# Part A

## §1 Search bar (item 1)

A search box above the table, on the same row as the filters in §2.

- Placeholder: *Search No., name, number, issuer, notes…*. Clear button on
  (`setClearButtonEnabled`). **Ctrl+F** puts the cursor in it; **Esc** in the
  box clears it.
- It filters as you type, with a short delay (about 150 ms) so a 200-row
  vessel doesn't rebuild on every key.
- It matches case-insensitively, as a plain "contains" (no wildcards), on:
  No., name, certificate number, issued by, place of issue, applies to, and
  notes. The tooltip lists these fields, because three of them are not
  columns and a match on an invisible field would otherwise look like a bug.
- Several words narrow the result: `IOPP 2025` keeps rows that contain both
  words, in any of the fields.
- It searches the **chosen vessel only**, inside the current category tab and
  the §2 filters. That is the same scope as everything else on the screen.
- The search text is kept when the vessel or tab changes, and is not saved
  between runs.

**Where the rule lives.** "Does this certificate match this text" is a pure
function. Put it in the service layer, beside `CertificateListRows`, and
unit-test it there, not in the widget (`CLAUDE.md` §4 rule 3).

## §2 Filters and sort (item 8)

One row above the table: **[Search…] [Status ▾] [Document ▾] [Sort by ▾ ↑↓]**.

**Status** replaces today's "Needs attention" checkbox. Pick one of:

| Entry | Shows |
|---|---|
| All certificates *(default)* | everything |
| ⚠ Needs attention | the §3 rule, exactly what the attention line counts |
| Expired | expiry, or the active short-term extension, is past |
| Expiring soon | Critical or Expiring Soon (within the expiring-soon threshold) |
| Survey overdue | a survey window closed unsatisfied |
| Survey window open | today is inside a window |
| Survey due soon | a window opens within the due-soon threshold |
| Short-term extension | an active extension |
| Does not expire | no expiry date |
| No issue date | added in Part B (§6); leave it out of Part A |

**Document** has three entries: All · With document · Without document.
With an active short-term extension, "with document" counts either document
(§7).

**Sort by** has these entries: No. *(default)* · Name · Issue date · Expiry
date · Days left · Status · Attached on (§5). The ↑↓ button flips the
direction.
- It drives the table's existing header sort, so it saves through
  `TableHeaderSettings` the way a header click already does.
- Clicking a column header still works, and the drop-down follows it.
- The default directions are the useful ones: Days left and Expiry ascending
  (soonest first), Attached on descending (newest first).
- Blank dates sort last in both directions. "Does not expire", and no issue
  date in Part B, sit at the bottom, not the top.

**Behaviour**

- The filters combine with each other, with the category tab and with the
  search (AND).
- `setNeedsAttentionFilter(bool)` stays the public entry point and now picks
  or un-picks "⚠ Needs attention". The attention line's **View** button also
  **clears the search and sets Document to All**. Otherwise View can land on
  an empty table, which looks like the alert was wrong.
- The **category tab counts and red dots do not change** with search or
  filters. They count what needs attention per category for the whole
  vessel, as they do today (`certificate-category-tabs-spec.md`).
- When nothing matches, the table area shows *"No certificates match. Clear
  filters"*, where "Clear filters" is a link that resets search, Status and
  Document. It must never be a blank grid.
- The status bar or the area under the table says *"Showing 12 of 87"*
  whenever any filter or search is active.
- Status and Document are kept when the vessel or tab changes, and are not
  saved between runs. Sort is saved, as today.

**Where it lives**
- Today `CertificateListRows::build()` takes a vessel, a category and a bool.
  It should take one criteria struct (category, status filter, document
  filter, search text).
- The filtering happens there, so it is testable without a window.
- `Row` needs "has a document" and the attached-on date (§5). Read the active
  attachments **for the vessel in one query**, not one per row. The renderer
  should then use what the row carries, instead of asking the service per
  row as it does now.
- The four widgets go into a new `CertificateListFilterBar` (ui). See §9 for
  the reason.

## §3 Survey windows leave the attention line (item 6)

**The problem.** An intermediate window is open for 18 months, from the 2nd
anniversary −3 months to the 3rd +3 months, and an annual window for 6. Each
certificate sits in "⚠ needs attention" for that whole time, so the line is
always full and stops meaning anything.

**Decision (developer, 16 Dec 2026):**

- "Survey Due" (window open) and "Due Soon" (window opening) **stay coloured
  in the table and keep their status text**. Nothing on the row changes.
- They **no longer count as needing attention**. That covers the attention
  line, the sidebar/section badge, the category red dots, and the ⚠ Needs
  attention filter.
- An open window **counts again when it closes within N days**. N is a new
  threshold, *"Survey window closing"*, on the Alerts tab, default **30**.
- Overdue surveys, Expired, Critical and Expiring Soon count exactly as today.
  So does an active short-term extension; its expiry is judged like any
  expiry.

**One definition, one place.** Add a domain function next to
`computeCertificateState()`, something like
`bool needsAttention(const CertificateState&, const AlertThresholds&, QDate today)`.
- **Every** consumer must call it: the list filter, the category tallies, and
  `CertificateAlertProvider`.
- `docs/roadmap-and-pending.md` has carried "badge and list share one
  calculation" since v1.0. It was left alone because joining them "could
  change what the badge counts". This round changes what the badge counts on
  purpose, so it is the moment to do it:
  - Make `CertificateAlertProvider` count through `CertificateListRows` (or,
    at minimum, through this one function).
  - Strike the item off the roadmap.
  - Add a test that the badge count and the ⚠ filter's row count agree for
    the same data.

**The setting.**
- `AlertThresholds` gains `surveyClosingDays`.
- It is stored the way the existing three thresholds are: migration 006 makes
  them columns of the single `app_setting` row. That means **a new migration**
  adding the column with default 30. Never edit 006.
- It goes on the Alerts tab in `app/AlertThresholdSettings`, with one
  sentence of help: *"An open survey window counts as needing attention only
  in its last N days. Until then it is highlighted in the list."*
- Validation: 1–365, and not more than the due-soon threshold.

**The status text.** In the last N days the row's status still reads
"Survey Due". The reason line (the tooltip / description that already says
*"window … is open until …"*) adds *"— closes in 12 days"*. Nothing else on
screen changes.

## §4 Typing dates: dd/mm/yyyy in edit fields (item 3)

**The problem.** Date fields use the house display format `dd MMM yyyy`
(`core/HouseDate`, added by the Documents chat for one English month name
everywhere). Typing a month *name* into a `QDateEdit` section is slow and
awkward, so entering dates by hand is painful.

**Decision.**
- **Entry fields use `dd/MM/yyyy`, all digits. Displayed dates do not
  change.** Tables, reasons, the PDF, tooltips and labels keep `dd MMM yyyy`,
  which is the unambiguous one to read.
- This is a change to `widgets/HouseDateEdit::apply()`, so it applies to
  **every date field in every module**. That is on purpose: one way to type a
  date in the whole program. Entry and display are two separate things:
  - `core/HouseDate` gains an entry-format function next to `dateFormat()`
    (e.g. `entryFormat()` returning `dd/MM/yyyy`).
  - `HouseDateEdit::apply()` uses it, and keeps setting the C locale.
  - `tst_HouseDateFormat` still forbids a bare `setDisplayFormat` anywhere
    else. Adjust that test only as far as the new function needs.
- **This touches the Documents module's date fields** (publish dialog,
  effective and review dates). Record it in the roadmap's shared-code list
  (see the top of this spec) so the Documents chat isn't surprised.

**Typing must work like this** (check it in a test where Qt allows,
otherwise in the report's on-screen list):
- Clicking or tabbing into the field selects the **day** section, so typing
  replaces it.
- `16122026` with no separators gives 16/12/2026. Each section moves on by
  itself once it is full.
- `16/12/2026` gives the same.
- `16.12.2026` and `16-12-2026` give the same too: `.` `-` and space move to
  the next section. People copy dates from certificates that use dots.
  Handle it in `HouseDateEdit` with an event filter or similar, never per
  dialog.
- The calendar pop-up stays.

## §5 When was the document attached (item 4)

`certificate_attachment.created_at` already records this; it is just never
shown.

- **New column "Attached"** after the Document (📎) column. It shows the
  attach date in the display format, is blank with no document, and sorts
  chronologically (`DateItem`). Like every column, its width and position
  are saved.
  - The stored value is a UTC timestamp. Show the **local** date of it,
    through `HouseDate`.
- The 📎 tooltip reads *"Attached 12 Dec 2026 — click to open"*.
- In the Add/Edit dialog, the current-document line also says *"attached
  12 Dec 2026"*.
- In Part B (§7), when a short-term document is the one shown, these show
  **its** date, taken from the extension row's `created_at`, and the tooltip
  says it is the short-term certificate.
- The CSV export does **not** gain the column. The CSV is the certificate
  register, and the import does not take attachments.
- Out of scope, but noted in the roadmap as a possible later item: a
  per-certificate *attachment history* window (every past document, attached
  on / replaced on, open from the archive). The soft-deleted rows already
  hold the dates. Check first that archived rows can still find their file.

---

# Part B

## §6 "No issue date" (item 7)

**Decision (developer, 16 Dec 2026):**
- Add a tick, **"No issue date"**, next to the issue date, the same as "This
  certificate does not expire".
- Ticking it **switches off annual and intermediate survey tracking**, like
  no-expiry does.
- Expiry is still tracked.
- The old `1990-01-01` placeholders are converted.

**Schema.** `certificate.issue_date` is `NOT NULL` (migration 003, rebuilt in
011). Making it nullable needs a **new migration in TABLE-REBUILD mode** (first
line `-- MIGRATION-MODE: TABLE-REBUILD`, `core/MigrationApplier`). Follow 011's
shape: the full column list, every index and every CHECK carried over. The
pre-migration backup (`core/PreMigrationBackup`) already protects it.

**Converting the placeholders, in the same migration:**
- Rows with `issue_date = '1990-01-01'` **and neither survey required** get
  `issue_date = NULL`.
- On those rows, remove the placeholder sentence from `notes`: the exact text
  of `CertificateIssueDatePlaceholder::note()`, plus the line break `noteFor()`
  adds. Nothing else in the notes changes.
- Bump `revision` and set `updated_at` / `updated_by` on every changed row
  (`CLAUDE.md` §6.5), the way any earlier data-changing migration did.
- Rows with the placeholder **and** a survey required are **not** converted.
  Without an issue date their surveys would silently stop being tracked. List
  them by vessel, No. and name in the round report, so the developer can
  enter the real issue date or untick the surveys by hand.

**The rules:**
- The domain: a null `issueDate` means "no issue date", as a null
  `expiryDate` already means "does not expire". Add `hasIssueDate()` beside
  `neverExpires()`.
- Validation (`CertificateValidation`):
  - With no issue date, "expiry after issue" and "survey date not before
    issue date" are skipped.
  - No issue date **plus** a survey required is refused, with the message:
    *"Surveys can't be tracked without an issue date — enter the issue date
    or untick the surveys."*
  - The form prevents it in the first place, and the repository refuses it
    as well.
- `computeCertificateState()`: no issue date means no survey tracking. It
  reaches the same state as `requiresAnnual/Intermediate = false`. Expiry is
  judged as usual.
- The form: ticking "No issue date" disables the issue date field and clears
  and disables the two survey ticks and the intermediate mode. Unticking it
  re-enables them, as `applyExpiryRule()` already does for no-expiry. Note
  that **both** ticks can disable the survey boxes; the boxes are enabled
  only when neither is ticked.
- **Everywhere an issue date is typed, the tick is there too.** That means
  the Add/Edit form, and the renewal dialog if it asks for a new issue date.
  Claude Code should find any other place.
- The list: Issue Date is blank and sorts last (§2). The §2 Status filter
  gains **"No issue date"**.
- The PDF statement shows "—".
- CSV:
  - **Import:** an empty issue date is accepted and means "no issue date".
    If the same row also says a survey is required, the row is invalid with
    the validation message above.
  - The **"use a placeholder issue date" option in the import preview is
    removed.** It has nothing left to do.
  - Remove `CertificateIssueDatePlaceholder` and its tests once nothing uses
    them. The migration is the last place `1990-01-01` is mentioned, plus
    one line in `PROJECT-STATUS.md` saying why.
  - **Export:** an empty cell.

## §7 The short-term certificate's document (item 2)

**What happens today.** When an extension starts with a document, the file is
copied in and its path is stored on the extension row. Then:
- The 📎 still opens the **original** certificate.
- When the extension is resolved, the short-term file **stays in the live
  folder** forever. `CertificateExtension.h` says this on purpose: "Resolving
  the extension does nothing to it at all."

The developer has now overruled that.

**Decision (developer, 16 Dec 2026): show it first, keep the original.**

1. **While an extension is active and has a document, the short-term
   document is the one the certificate shows.** The original stays exactly
   where it is.
   - The 📎 cell shows `📎 ST`. Clicking it opens the short-term document.
     Its tooltip reads *"Short-term certificate, attached 12 Dec 2026 — click
     to open"*.
   - The Attachment menu offers **Open Short-Term Certificate** (first),
     then **Open Full-Term Certificate**, shown only when one exists. It also
     offers **Attach Short-Term Certificate…**, shown only while an extension
     is active, which adds or replaces the extension's document. A replaced
     short-term document goes to the archive like any replaced file. The
     other entries stay as they are; "Attach File…" still means the
     full-term certificate.
   - The §5 "Attached" column and the §2 Document filter go by whichever
     document is shown.
2. **When the problem is solved, the short-term file goes to the archive.**
   - "Solved" means the extension is resolved, by **whichever route resolves
     it**: the Resolve button, a renewal that ends it, or any other place.
   - Put the file move in **one service method** (e.g.
     `CertificateAttachmentService::archiveExtensionDocument(...)` called from
     a single "resolve extension" service step) that every route calls, so
     that no route forgets it.
   - Use the same `archive/` folder and archive marker as replaced
     certificate documents (`CertificateAttachmentStorage`,
     `ManagedFileStore::moveToArchive()`).
   - **The order is the safety rule:**
     1. Copy into the archive.
     2. In the same write that soft-deletes the extension row, set its
        `attachment_path` to the archived path.
     3. Then remove the live file.

     A failure part-way leaves an extra copy, never a row pointing at
     nothing (the attachment spec's own ordering rule, §7).
   - If the file can't be moved, the extension is still resolved. Say so in
     a warning, as Delete Attachment already does for a file that would not
     go. Don't hide it.
   - Update the comment in `CertificateExtension.h` that says resolving does
     nothing to the file, and give the reason (this spec, §7).
3. **Catch-up for extensions already resolved.** Their documents are still in
   the live folder, which is what the developer noticed.
   - Add a one-off, **idempotent** pass that moves the document of every
     resolved extension whose path is not already under `archive/`, and
     updates its row.
   - It only acts on rows in this installation's scope.
   - It logs each file it moves and each one it can't, and quietly tries
     again at the next start if the folder was unreachable.
   - Run it where the existing start-up housekeeping runs.
   - Report how many files it moved on the developer's own data the first
     time the developer runs it, not on the real folder from Claude Code
     (`CLAUDE.md` §10.1).
4. **Deleting a certificate** keeps today's cascade: the extension's document
   is deleted, not archived. Nothing changes there.

## §8 Merge several files into one PDF (item 5)

**Decision (developer, 16 Dec 2026): both scans/photos and PDFs.**
- Images become PDF pages with what Qt already has (`QPdfWriter` + `QPainter`,
  in Qt Gui, which builds with MinGW).
- Joining PDFs needs a PDF library. Qt PDF cannot be built with MinGW, and the
  project has no PDF writer that can read existing PDFs.
- The developer **approves qpdf** (Apache-2.0) as a new dependency, subject
  to step 0 below. Record that in `CLAUDE.md` §2 with today's date and the
  reason.

**Step 0: prove the dependency first, before any merge code.**
- Get qpdf building as part of the normal CMake build, on the MinGW kit, in
  both `build\` and `build-release\` (§10.2).
  - Prefer pulling its source in through CMake, e.g. `FetchContent` pinned to
    a release tag, so the same codebase builds on Windows, macOS and Linux.
  - qpdf needs zlib and a JPEG library, and has a built-in "native" crypto
    option, so it needs no OpenSSL.
- Its DLLs or static libs end up in `dist\ShipManagement\` through the
  existing deploy step. Its licence text goes into `dist\` and into the repo.
- Report: how it was brought in, added build time, added size of `dist\`,
  and anything that would be different on macOS or Linux.
- **If it can't be made to build cleanly within this round, stop that part.**
  Ship the merge for images only: a selection that includes a PDF offers
  "Keep as separate files in one folder" with a one-line reason instead of
  "Merge". Report what blocked qpdf, so the developer can decide. Don't
  hand-write a PDF parser instead.

**Flow**
1. **Attach File…** (the Attachment menu, the Add/Edit dialog, the renewal
   dialog, the extension dialog, i.e. everywhere `AttachmentChooser` and
   `AttachmentSourceField` are used) now lets you **pick several files**
   (`getOpenFileNames`). It still remembers the last folder, as before.
2. One file behaves exactly as today.
3. Several files open a small **"Combine documents"** dialog:
   - The chosen files are listed in a list you can reorder: Up / Down /
     Remove, and drag. The order is the page order. It starts sorted by file
     name, which is usually scan order.
   - **Merge into one PDF** is the default when every file is a PDF or an
     image Qt can read.
   - **Keep as separate files in one folder** is the other choice. It does
     exactly what "Attach Folder…" does today, with these files.
   - If a file can't be merged (a `.docx`, say), Merge is disabled with
     *"name.docx can't be merged — keep them as a folder, or remove it"*.
4. Merging builds the PDF in a `QTemporaryDir`:
   - Each image becomes one A4 page, portrait or landscape to suit the image,
     fitted and centred, never enlarged beyond its own size.
   - Each PDF goes in with all its pages.
   - Then the result goes through the **normal** attach path
     (`replaceCurrent` / the extension document / the dialog's pending
     source), so naming, archive-on-replace and the per-vessel folder rules
     apply unchanged. The stored file is a `.pdf`.
5. A password-protected or unreadable PDF is refused, naming the file. Nothing
   is attached and the dialog stays open.
6. Check the file size: merging three phone photos (JPEG, ~3 MB each) must not
   give a PDF many times larger than the photos. If `QPdfWriter` re-encodes
   them losslessly and the file balloons, embed them as JPEG instead. Report
   the size you got.

**Where it lives.**
- Merging is generic: no certificate rules and no screens. Put it in
  **`src/core/`**, e.g. `core/PdfAssembler`, with
  `bool assemble(const QStringList& sources, const QString& outputPdf, QString* error)`.
- That makes qpdf a dependency of `ShipCore`. Record it in the roadmap's
  shared-code list. The Documents module will probably want the same thing
  for its File documents, and should find it there rather than build a
  second one.
- The "Combine documents" dialog is a UI piece. Put it in `src/widgets/` for
  the same reason.

---

## §9 Code size and layering (both rounds)

- `CertificateListWidget.cpp` is **416 lines**, the largest file in the
  module and on the roadmap's debt list. This round must **not** make it
  bigger. The filter bar goes into `CertificateListFilterBar`, and the
  filtering rules into the service layer (§1, §2). Take the chance to bring
  the widget under ~300 if a clean seam shows up, and report its size before
  and after.
- `CertificateAttachmentActions.cpp` will grow with §7's menu entries. If it
  passes ~300, split it along a real seam (e.g. the short-term entries).
- The layering rules are unchanged:
  - Matching, filtering, `needsAttention` and the issue-date rules are
    domain/service code with unit tests.
  - Widgets only show and forward.
  - No SQL outside repositories.

## §10 Tests

Add or extend:
- **Search:** each of the seven fields matches; case; several words; no
  match.
- **Filters:** every Status entry on a hand-built set; Document with and
  without a document, including a short-term document (Part B); combinations
  with the category and the search.
- **Sort:** blank dates last in both directions.
- **`needsAttention`:**
  - Window open with 31 and with 30 days left, at the threshold edge.
  - Window opening (Due Soon) is not counted.
  - Overdue, expired, critical and expiring soon are counted.
  - An extension that is expiring is counted.
- **Badge vs filter:** the same count for the same data (§3).
- **The setting:** the migration adds it with 30; it is read and saved; the
  validation limits hold.
- **Date entry (§4):** the format and locale on a `QDateEdit` after
  `apply()`. Test the key handling for `.` `-` and space where it can be
  driven with `QTest::keyClicks`.
- **Attached date:** shown from `created_at`, as a local date.
- **Part B:**
  - The migration: placeholders converted only where no survey is required,
    the note sentence removed exactly, the other rows untouched,
    `foreign_key_check` clean.
  - Validation of no issue date with and without surveys.
  - CSV import of an empty issue date.
  - The §7 resolve route(s): the file is in `archive/` and the row points
    there. A file that can't be moved still resolves, with a warning.
  - Catch-up is idempotent: running it twice moves nothing the second time.
  - `PdfAssembler`: two PDFs, two images, mixed, a refused encrypted PDF, the
    page count of the result.

Every test uses throwaway folders and databases. Nothing touches the real
app-data folder (`CLAUDE.md` §10.1).

## §11 On-screen checks for the developer

**Part A** (Claude Code puts this list in its report):
1. Type part of a name, then a certificate number that isn't a column. The
   rows narrow. Ctrl+F and Esc work.
2. Status → each entry, then Document → With / Without. "Showing x of y" is
   right. "Clear filters" brings everything back.
3. Sort by Expiry date and by Days left, both directions. Blanks stay at the
   bottom.
4. A certificate with an annual window open is coloured but **not** in the ⚠
   line. One with the window closing within 30 days **is**. The Alerts tab
   has the new setting.
5. Open Edit and type `16122026`, then `16.12.2026`, in the issue date. Both
   give 16/12/2026. The list still shows *16 Dec 2026*. Do the same in a
   Documents date field (publish dialog).
6. The Attached column and the 📎 tooltip show dates.

**Part B:**
1. Tick "No issue date": the survey ticks grey out. Save; the list shows a
   blank issue date. Status → No issue date finds it.
2. The 1990-01-01 rows that had no surveys now read blank. Fix the reported
   rows that had surveys by hand.
3. Start an extension with a document: 📎 ST opens the short-term document,
   and the menu still opens the full-term one. Resolve it: the short-term
   file is now in the vessel folder's `archive\`.
4. Old resolved extensions: their short-term files have moved to `archive\`
   after one start.
5. Attach three files (two scans and a PDF), reorder them, and merge. One
   PDF, pages in order, a sensible size.

## §12 Docs to update in each round

- `docs/PROJECT-STATUS.md`: a dated entry for each round.
- `docs/roadmap-and-pending.md`:
  - The new "Shared code the Certificates module changed" list: §4
    `HouseDateEdit`/`HouseDate` entry format; §3 `AlertThresholds` and the
    Alerts tab; §8 `core/PdfAssembler`, qpdf and the widgets dialog.
  - Strike "badge and list share one calculation".
  - Add the attachment-history idea (§5).
  - Update the Certificate Control status line.
  - Re-read it first: the Documents chat edits it too.
- `CLAUDE.md`: §2 (qpdf, Part B); §11 (Certificate Control v1.1).
- `docs/certificate-control-spec.md`: a short "v1.1 changes" note pointing
  here, without rewriting its sections.
- After both parts pass the on-screen check, tag
  **`certificate-control-v1.1`** (push only when the developer says so).
