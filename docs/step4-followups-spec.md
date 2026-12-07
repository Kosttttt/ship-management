# Step 4 follow-ups — Settings tabs, a window that fits, editing without hunting

Version 1.0. From the developer's on-screen check of step 4 (7 Dec 2026),
with screenshots. Step 4 itself works (properties, Rev 0, change type,
effective date, superseded bar, register, CSV, archive). Five things to fix.
**One round, five parts, in this order.**

---

## 1. A shared UI library (decided: do it now)

Step 4 put `LookupListEditor` — a 261-line widget — into `core/` as a
header-only file, because core does not link Qt Widgets and the shell and the
modules had no shared screen library. It works, but it breaks "core has no
screens", and every future shared widget would repeat the trick.

- New static library **`ShipWidgets`** in **`src/widgets/`**: links
  `ShipCore` and `Qt6::Widgets`, nothing else. Shared **UI-layer** pieces
  only — no business rules, no SQL (`CLAUDE.md` §4).
- Move `LookupListEditor` there as an ordinary `.h` / `.cpp` pair (with
  `Q_OBJECT` if it wants signals). `core/` keeps `LookupItem`,
  `LookupItemRepository`, `LookupListDefaults` — those are not widgets.
- `ShipApp` and `ShipDocuments` link `ShipWidgets`. `ShipCertificates` may,
  when it needs to. A module still never includes another **module's**
  headers; `src/widgets/` is shared ground like `core/`.
- Update `CLAUDE.md` §8 (folder layout: `widgets/  shared UI pieces used by
  the shell and modules; no business rules, no SQL`) and §5's note on
  `lookup_item`. The developer approved this change to the layout.
- Behaviour unchanged: the existing lookup-list tests pass untouched.

## 2. The window must fit the screen

**What the developer saw:** in a page's editor, **Save / Cancel are below the
bottom of the screen** even with the window maximised; they appear only after
leaving and re-entering Edit. **The window's height cannot be changed.**

**Likely cause — prove it before fixing:** the main window shows its screens
in a stack, and a stack's minimum height is the *largest* minimum of its pages.
The Settings page grew a fourth section in step 4 (Vessel types) and lays
everything out in one column (§3), so its minimum height may now exceed the
screen. That would make the whole window taller than the screen on **every**
module, push the editor's bottom row off-screen, and stop the window being
resized smaller. Write a test that measures `MainWindow::minimumSizeHint()`
(and each stacked page's) against a 1080-pixel-high screen less a taskbar —
**show it failing first** — then fix.

Rules from now on, tested:
- The main window's minimum height is **≤ 700 px** whatever module is shown.
- Any page that can grow (Settings, the register, long forms) scrolls
  instead of pushing the window taller.

If the cause is something else, say what it was in the report.

## 3. Settings in tabs

Screenshot: every section of Settings is squeezed into one column; the
Choose buttons, the vessel-type list and the backup buttons are cut in half
and unusable. The developer asked for tabs.

```
Settings
[ Alerts ] [ Attachment folders ] [ Vessel types ] [ Database backup ]
```

- One `QTabWidget`; each tab is its own page **inside a `QScrollArea`**, so
  nothing is ever squeezed — a tab that is too long scrolls.
- **Alerts** keeps its own Save / Discard changes (they belong only to the
  thresholds). The other tabs save as they do today.
- The last tab used is remembered (throwaway settings file in tests).
- A later module that needs settings adds a tab; nothing else moves.
- The status-bar backup link (3c) opens **Settings → Database backup** tab
  directly.
- `SettingsPage.cpp` is shared code (`app/`): note it in
  `docs/roadmap-and-pending.md` → "Shared code the Documents module changed".

## 4. Editing: Save and Cancel at the top

Confluence-style, and so they can never fall off the bottom again:

- In edit mode the header row shows **Save** and **Cancel** where **Edit**
  was (plus Ctrl+S for Save, Esc for Cancel with the existing "discard
  changes?" question if anything was typed). History, Publish… and
  Revisions… are hidden while editing — you publish what you have saved.
- Remove the bottom Save / Cancel row; the editor gets that space.
- Same for any other in-place editor in the module that has a bottom
  Save / Cancel row (search for them).

## 5. A new Manual or Collection starts with something to write in

**What the developer saw:** New Manual → then New section → then Edit:
three steps before typing anything.

- Creating a **Manual** also creates its first section, **"1 General"**;
  creating a **Collection** creates its first page, **"New page"**. Both are
  ordinary draft sections/pages — renamed by editing the title, deleted like
  any other.
- After creating, the tree selects that section/page and it opens **in edit
  mode** with the title selected, ready to type over.
- The same happens for **New section / New page** from the toolbar and the
  menu: the new item opens in edit mode with the title selected.
- File documents are unchanged (they open the upload as today).
- The empty-document message from 3c stays, for documents whose sections
  were all deleted.

## 6. The attention line counts documents as "certificates"

`AttentionLine` builds its text as "⚠ %1 certificates need attention",
written when Certificates was the only module. Step 4 added a document
review provider, so a review due is now **counted under "certificates"**
(or, if counts are kept apart, not shown at all — check which). That is
probably why the developer "didn't see" the review alert.

- The line names each module's count in that module's own words:
  `⚠ 93 certificates · 2 document reviews need attention · 4 vessels`.
  Add to `AlertProvider` a way for a module to name its own items
  (e.g. `QString itemNoun(int count) const`, "1 document review" /
  "2 document reviews"). This **is** a change to `app/` — note it in the
  roadmap's shared-code list.
- "· N vessels" counts vessels only; the Company library is not a vessel.
- The panel opened from the line lists the Company library as its own row
  ("Company library — 2 reviews due") with a View button that opens
  Documents → Register filtered to "Review due".
- Test: a company document with a review due within 30 days and none
  overdue appears in the line, with the right words, and View opens the
  filtered register.

## 7. Tests

- §1: lookup-list suites pass unchanged against the moved widget; a build
  check that no file under `src/core/` includes a `QtWidgets` header.
- §2: the minimum-height test, failing first; Documents editor with the
  window at 1920 × 1040 shows Save in view.
- §3: four tabs, each scrolls rather than squeezes (a tab's content taller
  than the tab gives a visible scroll bar, not a smaller widget); last tab
  remembered; the backup link opens the backup tab.
- §4: in edit mode Save/Cancel are in the header and Edit/Publish are
  hidden; Ctrl+S saves; Esc with typed text asks first; no bottom row exists.
- §5: New Manual → one section "1 General", selected, in edit mode, title
  selected; New Collection → one page; New section opens in edit mode.
- §6: as described above.
- Existing suites keep passing; list any changed assertion with its reason.

Follow `CLAUDE.md` §9 (and report files over the guideline). Write the
`PROJECT-STATUS.md` entry, update `docs/roadmap-and-pending.md` (shared-code
list: `src/widgets/`, Settings tabs, `AlertProvider` wording), clean Debug +
Release rebuild, redeploy `dist\` (app closed), commit (spec on its own
first), push. Do not launch the app.
