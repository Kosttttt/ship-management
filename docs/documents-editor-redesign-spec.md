# Documents — editor and library redesign

Version 1.0. Agreed with the developer on 8 Dec 2026 from a mockup (layout
below), after his on-screen check of the step 4 follow-ups: *"the edit window
and tools are not user-friendly or intuitive"*, and *"when you change
something in a section and click another section without Save, the change is
lost"*. References: Confluence and Notion (autosaved drafts, no edit mode),
Word / Google Docs (icon toolbar, styles, shortcuts), printed SMS manuals
(numbered headings, Warning / Caution / Note boxes, a controlled-document
header).

This round is **the editing experience** only. Word import and printed output
follow as their own rounds (§12).

---

## 1. Layout

```
┌ Library ──────────┬ Page ────────────────────────────────────┬ Side ──────────┐
│ [Filter library ] │ SMS-DM-02 · Deck Manual · Rev 3 in force │ On this page   │
│ ▾ Shipboard man.  │ 2 Mooring        [Draft · saved 10:42]   │  2.1 Respons.  │
│   ▾ Deck Manual   │                  [Preview] [Publish Rev 4]│  2.2 Prepar.   │
│      1 General    │ ↶ ↷ │ Heading 2 ▾ │ B I U │ • 1. ⇥ │ ▦ 🖼 🔗 │ ⚠ ⓘ │ ⋯ │
│      2 Mooring  ◀ │                                          │ Attachments (2)│
│      3 Anchoring  │ 2.1 Responsibilities                     │  [+ Attach file]│
│      + Add section│ …                                        │  file1.pdf     │
│   ▸ Circulars     │ ┃⚠ Warning: never stand in the snap-back… │                │
└───────────────────┴──────────────────────────────────────────┴────────────────┘
```

Both side columns keep 3c's behaviour (fold to a labelled strip, Reset layout).
Attachments move from the header button into the right column, with a
visible **+ Attach file** button — the developer could not find attaching.

## 2. No edit mode; drafts save themselves

- A page you may edit opens **directly in the editor**, showing its draft if
  it has one, otherwise its published content. The first change creates the
  draft. There is no Edit button and no separate edit screen. The **title is
  edited in place** at the top of the page, not in a separate box.
- A page you may not edit (Company library on a vessel installation, archived
  documents, superseded revisions) opens in the **reading view** — the same
  rendering as Preview.
- **Autosave**: the draft is written **3 seconds after the last change**, and
  immediately on: selecting another section/page/document, switching module,
  switching library, closing the window, and before Publish.
- **Save** stays (the developer wants it): a small button and **Ctrl+S**,
  "save now". 
- Status beside the title: `Draft · saving…` → `Draft · saved 10:42`.
  If a save fails: red `Not saved — <reason>`, retried every 10 s; leaving the
  page then asks *Keep editing / Discard these changes* — **never loses work
  silently**.
- **⋯ → Discard draft…** (confirmation) returns the page to its published
  content. On a never-published page it is not offered (Delete is).
- **Preview** shows exactly what the crew will see (numbering, boxes, header),
  read-only, with a "Back to editing" button.
- **Publish Rev N** is the one primary button; it saves first, then opens the
  existing publish dialog (change type, effective date). It shows the number
  it will create.
- Drafts are not what the crew sees: only Publish creates a revision, so
  autosave cannot put an unapproved change on board. Say so in the code
  where autosave is defined.

## 3. The toolbar

Icons (Qt standard icons where they exist, otherwise drawn as 3c did —
**no new dependency**), each with a tooltip naming the shortcut. Groups:

| Group | Items | Shortcuts |
|---|---|---|
| History | Undo, Redo | Ctrl+Z, Ctrl+Y |
| Style | drop-down: Normal, Heading 1, Heading 2, Heading 3, Caption | Ctrl+Alt+1/2/3, Ctrl+Alt+0 Normal |
| Text | Bold, Italic, Underline | Ctrl+B/I/U |
| Lists | Bullets, Numbering, Indent, Outdent | Tab / Shift+Tab in a list |
| Insert | Table (grid picker up to 8×8), Picture, Link (to a web address; links between pages come later) | Ctrl+K link |
| Boxes | Warning, Caution, Note | — |

- Buttons show their state (Bold lit when the cursor is in bold text; the
  style drop-down shows the current paragraph's style).
- When the window is narrow the last groups go into a `»` overflow menu —
  nothing is cut off.
- **Table tools are contextual**: when the cursor is in a table a small bar
  appears under the toolbar — insert row above/below, insert column
  left/right, delete row, delete column, delete table, header row on/off.
  The same items on **right-click** in a table. The old `+Row −Row +Col −Col`
  buttons go.
- Word paste cleaning (`WordPasteCleaner`) keeps working.

## 4. Automatic numbering

Numbers are **computed, never typed or stored** (`CLAUDE.md` §6.7 in spirit —
a stored number goes stale the moment a section moves).

- A Manual's sections are numbered by their position: 1, 2, 3; a subsection
  of 2 is 2.1, 2.2. Shown in the tree, the page title, breadcrumbs, the
  register's table of contents and search results.
- Inside a page, **Heading 1 / 2 / 3** continue from the page's number:
  in section 2.1, Heading 1 → 2.1.1, Heading 2 → 2.1.1.1. Shown in the
  editor, Preview, the reading view, the outline and Compare.
- Moving or inserting a section renumbers everything after it.
- **Collections are not numbered** (circulars and forms have their own
  references in their titles). File documents have no headings.
- The stored content and the stored title contain **no number**. New
  Manuals' first section is therefore titled **"General"** (shown as
  "1 General"), not "1 General" as the follow-ups round wrote.
- Existing titles that already begin with a typed number (test data) are left
  alone; the developer will tidy them. Do not strip them automatically.
- Search still finds a heading by its words; searching "2.1" is not required.

## 5. Warning, Caution and Note boxes

The standard boxes of a procedure, as a block in the page:

| Box | Look | Meaning |
|---|---|---|
| Warning | red edge, light red | danger to people |
| Caution | amber edge, light amber | danger to equipment / environment |
| Note | blue edge, light blue | information |

- Insert from the toolbar; the box holds ordinary text (bold, lists allowed).
  The box's label ("Warning") is drawn, not typed.
- Change kind or remove the box from right-click (removing keeps the text).
- **Must survive** save → reload, publish, history, Compare, Preview, search
  indexing, and Word paste. Choose the representation that does (the
  editor's HTML loses custom properties — prove the round trip with a test);
  record the choice in the code.

## 6. Pictures — resize, align, move

- **Select** a picture by clicking it: a frame with corner handles.
  **Drag a corner** to resize, keeping proportions.
- Right-click → **Size**: 25 % / 50 % / 75 % / 100 % of the page width, or
  "Original size"; **Align**: left / centre / right (a picture sits on its
  own line); **Replace picture…**; **Delete**.
- **Move**: drag the picture to another place in the text, or cut/paste.
  Free-floating pictures with text wrapping around them are **not** in this
  round (the editor component does not support them well); say so in the
  report if that changes.
- Size and alignment are stored with the page and survive publish, history,
  Compare and Preview. The stored picture itself stays as today
  (`document_image`, immutable, scaled on insert).
- Pasting a picture from the clipboard inserts it the same way as Picture….

## 7. Page header and outline

- **Header line** above the title: `SMS-DM-02 · Deck Manual · Rev 3 in force`
  (number and title from step 4's properties; "No revision yet" before Rev 0;
  "Archived" when archived). A future effective date: `Rev 4 takes effect
  15 Mar 2027`.
- **On this page** (right column): the page's numbered headings; clicking one
  scrolls to it; it follows the cursor while editing.

## 8. The library

- **Filter box** above the tree: narrows the tree to folders, documents and
  sections whose number or title contains the text (case-insensitive), with
  their parents shown. Esc clears it. (Full-text search stays in the top bar.)
- Section numbers in the tree (§4).
- **+ Add section** (Manual) / **+ Add page** (Collection) as the last row of
  an expanded document; it creates the item and opens it with the title
  selected, as the follow-ups round does.
- **Drag and drop**: reorder sections/pages within a document (renumbering
  follows), move a section under another section, move documents and folders
  between folders **of the same library**. A drop that is not allowed shows a
  "no" cursor and does nothing. Each drop uses the existing move code
  (`DocumentPageMoves`, `DocumentFolderMoves`), so the same rules and audit
  apply; Undo is not required.
- Drafts are visible in the tree: a small dot after a section with
  unpublished changes (already there — keep it).

## 9. Two fixes

1. **Lists: Delete for unused entries.** In vessel types, departments and
   change types, **Delete** is offered only for an entry nothing refers to
   (no vessel, document, revision or applies-to row — including soft-deleted
   rows' references, which stay meaningful for history). Soft delete, as
   always. Anything in use can still only be retired; the button explains
   why when greyed.
2. **No lost changes** — covered by §2. Add the test the developer's report
   describes: type in a section, click another section without saving, come
   back — the text is there.

## 10. Tests

On temporary databases and throwaway settings (`CLAUDE.md` §10.1). Prove
first where marked.

- Autosave: after 3 s idle; on section switch, module switch, library switch,
  close; Ctrl+S; failure path keeps text and asks before leaving.
  **The lost-change scenario of §9.2 failing first.**
- No edit mode: editable page opens in the editor; vessel / archived /
  superseded open read-only; first keystroke creates a draft; Discard draft
  restores published content.
- Toolbar: each action and shortcut; state follows the cursor; overflow at a
  narrow width keeps every action reachable; contextual table bar appears only
  in a table and each operation works.
- Numbering: sections, subsections and headings; renumbering after a move;
  Collections unnumbered; nothing stored with numbers.
- Boxes: three kinds, round trip through save, publish, Compare, search,
  paste.
- Pictures: resize keeps aspect ratio; size and alignment survive save,
  publish, Compare; drag-move keeps the picture.
- Library: filter; + Add section; drag-and-drop reorder, re-parent and
  folder moves; refused drops change nothing.
- Lists: Delete offered only when unused.
- Existing suites keep passing; list every changed assertion with its reason
  (several will change: the edit button, the bottom Save of the old editor,
  "1 General").

## 11. Code

- `CLAUDE.md` §4 and §9 as always: autosave timing and "is this page
  editable" are decisions, so they live below the UI (a small service or
  domain function), the widgets only ask.
- Expect `DocumentPageView`, `DocumentRichEdit`, `DocumentEditorToolbar` to be
  largely rewritten; split along the seams named here (toolbar, table bar,
  picture handles, boxes, numbering, autosave) so no file passes ~300 lines.
- Shared widgets that another module could use (e.g. an icon toolbar with
  overflow) go in `src/widgets/`.

## 12. Housekeeping and the new order

Update `CLAUDE.md` §11 and `docs/roadmap-and-pending.md`. The developer
asked for Word import and printing now, before sign-in, so the Documents
order becomes:

4. ✅ Document control register (+ follow-ups)
5. **Editor and library redesign** — this spec
6. Word import — a `.docx` split into sections by its headings
7. Printed output — PDF and direct print; company logo, header and footer
   (manual name and number, revision, date of issue, page x of y); Record of
   Revisions; List of Effective Pages; change bars
8. People & sign-in + approval workflow (identity; roles stay last)
9. Office → vessel distribution & acknowledgement
10. Forms, checklists & records
11. Audit reports & dashboard
Later: links between pages, templates, **flowcharts in the editor**.

Then as always (`CLAUDE.md` §10.2): `PROJECT-STATUS.md` entry; clean Debug
and Release builds in `build\` and `build-release\`; full suite in each;
redeploy `dist\` from `build-release\` with the app closed; both SHA-256s in
the report; commit (spec on its own first); push. Do not launch the app.
