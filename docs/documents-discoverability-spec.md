# Documents — making the library usable without knowing where to click

Version 1.0. From the developer's first real use of the library (step 3b).
Everything worked; almost nothing could be **found**.

---

## 1. What happened, and why

| The developer… | Because |
|---|---|
| created "Office", "Deck manual", "MLC" as **pages inside the SMS manual** instead of folders/documents | New folder / New document exist only in a right-click menu (`DocumentLibraryMenu`), and what it offers depends on *where* you right-click — on a manual it offers pages of that manual |
| created SOPEP as a **page in the old "V TRE" collection** instead of a File document in Shipboard manuals | same |
| found **Standard vessel folders…** once and couldn't open it again | same menu, same condition |
| saw **no attachments** | he folded the right panel during the step 3b check; folded, it leaves **no control to bring it back** (the left panel has "▸ Library", the right nothing), and the fold is remembered |
| saw **"This document has no pages yet"** with the SMS manual selected | a **bug**: selecting a document (not one of its pages) shows the empty message even when it has pages |

Also: the tree marks kinds with text `[M]` `[C]` `[F]`, and every child of a
manual is called a "page" — the developer's words are folders, manuals,
sections, files.

## 2. Rule for this round

**Every action is reachable from a visible button.** Right-click stays, as
a shortcut to the same actions — never the only way.

## 3. A toolbar above the library tree

Directly under the Library drop-down, always visible:

```
Library [Company ▾]
[ New ▾ ]  [ ⋯ ]
```

**New ▾** — every item says *where* it will be created, from the current
selection:

```
New folder in "Office"
New Manual in "Office"…
New Collection in "Office"…
New File document in "Office"…
───────────────
New section in "Deck Manual"          (only when a manual or one of its sections is selected)
New subsection under "2.1"            (only when a section is selected)
New page in "Circulars 2026"          (only for a collection)
```

Target rules: a folder selected → inside it; a document or section
selected → the folder that holds the document (and, for sections, that
document); nothing selected → top of the library. Greyed with a tooltip
where the library is read-only (company library on a vessel).

**⋯** — Rename…, Move to…, Delete…, then, office only: **Standard vessel
folders…**, and on a vessel library **Apply standard folders**. Also
**Reset layout** (§6).

## 4. Words and icons

- Children of a **Manual** are **sections** ("New section", "New
  subsection", "Delete section"); children of a **Collection** are
  **pages**. "Page" disappears from Manual menus, buttons and messages.
- Replace `[M]` `[C]` `[F]` with **icons**: folder, manual (book),
  collection (stack), file (document). Qt standard icons where suitable
  (`QStyle::SP_DirIcon`, `SP_FileIcon`, …), small drawn ones otherwise — no
  new image library. Tooltip on each says the kind ("Manual · Rev 4").

## 5. The middle column says what's selected — and offers the next step

- **Folder selected:** its name and path, a list of what's in it (folders
  and documents, with kind and revision), and buttons **New folder here**,
  **New document here ▾**.
- **Manual or Collection selected (the document itself):** name, kind,
  current revision and date, and its **table of contents** (sections or
  pages, clickable); buttons **New section** / **New page**, and for a
  Manual **Publish revision…** and **Revisions…**. Fixes the "no pages yet"
  bug: that message appears only when there really are none, with a
  **New section** button beside it.
- **Empty library:** "This library is empty." with **New folder** and
  **New document ▾**.
- **File document:** as built in 3b.

## 6. The side panels can't get lost

- Folding is a **state**, not a splitter dragged to zero: dragging a side
  panel to zero folds it (`setCollapsible(false)` plus an explicit fold).
- A folded panel leaves a **visible strip** on its edge with a labelled
  button: **▸ Library** on the left, **◂ Attachments (2)** on the right —
  the count always shown, so files are never invisible.
- Above the page, an **Attachments (2)** toggle button as well.
- **⋯ → Reset layout** restores the default widths and unfolds both.
- Attachments panel shows for pages and sections; hidden only for File
  documents and folders, and then the strip says why ("A File document
  is the file itself").

## 7. Two small things from the status bar

- **"Automatic backup did not run — see Settings"** is shown every start
  and doesn't say why. Make it say the reason ("the backup folder D:\… is
  not available", "no folder chosen") and make it a **link that opens
  Settings → Database backup**.
- **Backup before a database update** (promised to the developer after
  3b's table rebuild): when `MigrationRunner` finds migrations to apply on
  an existing database, it first writes a checked copy with the existing
  `DatabaseBackup` (`VACUUM INTO`, `integrity_check`) into the data folder
  as `ship-management.before-migration-<NNN>-<yyyy-MM-dd_HHmmss>.db`, and
  logs it. If that copy fails, **don't migrate** — stop with a clear
  message (the program can't safely continue). A brand-new empty database
  needs no copy. Keep the last 5 of these; never touch other files.

## 8. Tests

- Toolbar: New ▾ offers the right items with the right target for each
  selection (folder / document / section / nothing / read-only library);
  creating from it lands where the item said.
- Wording: no "page" in any Manual menu, button or message (search the
  strings); Collection still says "page".
- Middle column: a manual with sections selected shows its contents and
  **not** "no pages yet" — prove this fails on the current code first;
  an empty one shows the message with New section.
- Panels: drag-to-zero folds; the strip with the count appears; unfolding
  restores the width; Reset layout unfolds both; state survives restart
  (throwaway settings file). Prove "folded right panel can be reopened"
  fails today.
- Backup status: the message carries the reason; clicking opens Settings.
- Backup before migration: a pending migration on an existing database
  writes a checked copy first; a failing copy stops the migration and
  leaves the database untouched; a new database writes none; only 5 kept.

Follow `CLAUDE.md` §9. `PROJECT-STATUS.md` entry, clean Debug + Release
rebuild, redeploy `dist\` (app closed), commit, push.
