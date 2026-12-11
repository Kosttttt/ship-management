# Documents — editor fixes after the first real use

Version 1.0, 11 Dec 2026. From Claude Code's own on-screen test of step 5
(the editor and library redesign), run against a throwaway data folder, and
agreed with the developer. Step 5 mostly works: autosave, the lost-change fix
(§9.2 confirmed on screen), numbering, outline, filter, picture resize and
align, list Delete, Publish. Eight bugs and a handful of rough edges remain.
**One round.**

---

## 1. Finish `--data-dir` (already written, uncommitted)

Claude Code added `--data-dir <folder>` so a manual run can never touch real
data (`CLAUDE.md` §10.1). It moves the database, logs and every remembered
setting into that folder and puts `— THROWAWAY DATA: <path>` in the title bar.

- Add its test: with `--data-dir`, nothing is read from or written to the
  normal app-data location or the normal settings store; the title carries
  the marker; a missing folder is created; an unwritable one gives a clear
  error and the app does not start on real data instead.
- Record it in `CLAUDE.md` §10.1 as **the** way to run the app for a check.
- Shared code (`core/Database`, `main.cpp`): note it in
  `docs/roadmap-and-pending.md`.

## 2. Bugs — each proved failing first

1. **"+ Add section" in the tree does nothing.** The first click selects the
   document; the second does nothing (likely the tree reload destroys the row
   before the action runs). One click must create the section and open it
   with the title selected — exactly as the overview's button does, through
   the same code. The existing test only checks the row exists; test the
   click.
2. **A heading looks like body text while you write it.** Heading 1/2/3 must
   look like headings **immediately** (size and weight, the same as after a
   reload) — in the editor, Preview and the reading view alike.
3. **The table bar appears inside a Warning / Caution / Note box and can
   break it.** In a box: no table bar, no table items on right-click, and no
   table operation can change the box (Tab at the end must not add a row).
   A test tries every table action inside each kind of box and proves the box
   is unchanged and still recognised as its kind.
4. **The publish dialog shows the date with a Cyrillic month** ("11 гру
   2026") from the Windows locale. Every date editor and date shown in the
   app uses the house format (`dd MMM yyyy`, English). Search for every
   `QDateEdit` / `QLocale`-dependent date display, not only this one.
5. **Picture Size / Align silently do nothing** when right-click lands
   slightly off the picture. Right-clicking a picture selects it first;
   the picture items appear **only** when a picture is selected.
6. **Clearing a page keeps the old heading style.** Ctrl+A, Delete, type →
   the text is Heading 2. An empty page starts as Normal.
7. **The outline goes stale.** When the middle shows something other than a
   page (a document's overview, a folder, the register), "On this page"
   empties and says so ("Select a section to see its headings").
8. **"Draft · saved 12:46" stays after Publish.** After publishing, the
   status reads `Rev N published 10:42` (or nothing) until the next change.

## 3. Improvements (agreed)

1. **Heading numbers shown in the text**, not only in the outline: in
   section 1, a Heading 1 reads **"1.1 Purpose"** in the editor, Preview and
   reading view. The number is drawn, not typed or stored (step 5 §4 still
   holds); the cursor cannot enter it. Print (step 7) will need the same.
2. **One word for one thing.** A Manual's children are **sections**, a
   Collection's **pages** — in the tree row, buttons, dialogs ("New
   section", not "New page"), field labels and confirmations. Use 3c's
   `DocumentWords` everywhere; a test greps the UI strings for mismatches.
3. **Warning / Caution / Note boxes span the full text width**, however short
   the text.
4. **Pictures:** selection shows a frame and handles **without** tinting the
   picture blue; the handle grab area is **8 px**; the right-click menu puts
   the picture's own items first (Size, Align, Replace, Delete picture) and
   drops the generic duplicate "Delete".
5. **Owner departments and change types also in Settings.** Settings gets a
   **Documents** tab provided by the module itself: add an optional
   `IModule` method (e.g. `createSettingsPage(QWidget*)`, default returns
   nothing) and let Settings add a tab for each module that returns one —
   so a module still plugs in without changes to the shell (`CLAUDE.md` §7).
   `⋯ → Lists…` in Documents stays. Shared code: note it in the roadmap.
6. **The empty-library invitation sits beside its buttons**, not mid-column
   with the buttons at the bottom.
7. **The `»` toolbar overflow:** leave it. The window's minimum width keeps it
   from appearing today; it is there for smaller screens and larger fonts.

## 4. The tidy-up (debt)

Before Word import adds to them, bring these back under ~300 lines along the
seams already recorded in the roadmap:
`DocumentLibraryTree.cpp` 362, `DocumentsWidget.cpp` 359,
`DocumentLibraryTreeBuilder.cpp` 336, `LookupItemRepository.cpp` 343,
`DocumentPageView.cpp` 316, `DocumentPictureTools` 314.

For `DocumentsWidget`, whose `connect*()` methods reach most of its private
members: one option is a small `DocumentsWiring` helper that is given the
pieces it connects (the tree, the page view, the presenter…) as arguments,
rather than reaching into the widget — so nothing has to become public.
If you find a cleaner seam, use it and say why. No behaviour change; the
suite proves it.

## 5. Running the app for a check (rule — the developer approved this)

Claude Code may launch the app to look at something only like this:
- **always with `--data-dir`** pointing at a fresh throwaway folder;
- the build it launches is **its own** (`build\` or `build-release\`), never
  `dist\`, which is the developer's;
- it **never interacts with the developer's own window** — not even to
  minimise it. If that window is in the way, it asks the developer to move or
  close it;
- it closes its own instance afterwards and says in the report what it ran
  and what it saw.

Add this to `CLAUDE.md` §10.1, beside `--data-dir`. Automated tests remain
the proof; a manual run is for looking.

## 6. Tests and finish

Each bug in §2 proved failing first. Tests for §1, §3.1–3.6. The full suite
keeps passing; list each changed assertion with its reason.

Then `CLAUDE.md` §10.2: `PROJECT-STATUS.md` entry; roadmap (shared code:
`--data-dir`, `IModule` settings page; debt list updated); clean builds in
`build\` and `build-release\` with the full suite in each; redeploy `dist\`
from `build-release\` with the developer's app closed (ask him if it is
running); both SHA-256s in the report; commit (spec on its own first); push.
