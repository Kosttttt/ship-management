# Documents step 3 — attachments and search

Version 1.0. Step 3 of `docs/document-management-spec.md` §3.

Decided with the developer: **attached files are stored inside the
database**, like page pictures — every backup holds them, and in step 6
they travel to vessels inside the package with their page. No folder to
choose or copy.

---

## 1. Attachments

### 1.1 What the developer gets

On every page, under its content, an **Attachments** list: name, version,
size, date, description. **Add file…**, **Upload new version…**, **Open**,
**Save as…**, **Remove**, **Versions…**.

### 1.2 Attachments follow draft → publish

An attached form in a manual is a controlled document, so it follows the
same rule as page text — **only a published revision counts**:
- Adding a file, uploading a new version, or removing a file makes the
  page **have unpublished changes**, exactly like editing its text.
- **Reading** a page shows the attachments **as published** with its
  latest revision. Editors see the draft set, with *new*, *new version*,
  *to be removed* marked.
- **Collection space:** publishing the page publishes its attachment
  changes. **Manual space:** a page whose only change is an attachment
  appears in **Publish revision…** like any changed page.
- Each published page revision records **which attachment versions it
  was published with**, so step 2's history shows the right files for an
  old revision, and **Compare** lists attachment changes under its legend:
  "Fire_drill_form.docx v2 → v3 · Muster_list.pdf added · Old_form.doc
  removed".
- **Restore** (step 2) of an old revision restores its attachment set into
  the draft too.

### 1.3 Storage

- `document_attachment` — one row per attached file on a page: `page_id`,
  display `name`, `description`, standard audit/sync columns.
- `document_attachment_version` — **immutable**: `attachment_id`,
  `sequence`, `data` (BLOB), `size_bytes`, `mime_type`,
  `original_file_name`, `note`.
- `document_page_revision_attachment` — which attachment versions each
  page revision was published with.
- How "removed in the draft" is represented is Claude Code's call; it must
  be undoable until publish, as page withdrawal is.

**Limit: 25 MB per file.** A bigger file is refused before anything is
written: "This file is 41 MB. Files up to 25 MB can be attached — a large
drawing can be kept outside the program and its location noted on the
page." Empty files are refused too.

### 1.4 Opening and saving

- **Open** writes that version to a temporary folder of the program's own
  (under `QStandardPaths::TempLocation`, cleaned when the program closes
  and on the next start) and opens it in the computer's normal viewer.
  Tell the user it's a copy: "Opened a copy. To change the file, edit it
  and use Upload new version." Never open the stored bytes in place —
  there is no place.
- **Save as…** writes the chosen version wherever the user picks.
- Any version can be opened or saved from **Versions…**.

### 1.5 Who may change what

The step 1 rule: on a vessel, company spaces are read-only — Open and Save
as… work there, Add / Upload / Remove don't, refused in the repository.

## 2. Search

### 2.1 What the developer gets

A **search box** at the top of the left panel. Typing at least two
characters and pressing Enter lists results across **every space this
installation can see**:

```
5.2 Fire Drills                    SMS Manual › Chapter 5
…drills shall be carried out at least once a month…

Fire_drill_form.docx (attachment)  SMS Manual › Chapter 5 › 5.2
```

Clicking a result opens the page with the search words highlighted.
**Clear** returns to the tree.

### 2.2 What is searched

- Page **titles** — all pages, drafts included.
- Page **text** — the **latest published revision**. Unpublished draft text
  isn't searched (it isn't the document yet); a draft-only page is found by
  its title.
- Attachment **names and descriptions**. **Not the text inside** attached
  files: reading inside a PDF needs a PDF library, which isn't available
  for MinGW (see the module spec), and inside Word files needs an unzip
  library. Say this in the search box's tooltip, so nobody expects it.

Case-insensitive. Several words → pages containing all of them.

### 2.3 How

Page content is HTML, so searching it directly would match tags. Each
published revision gets its **plain text** written next to its content at
publish time. Revisions are immutable, so this text can never go stale —
the one kind of stored derived value `CLAUDE.md` §6.7 has no quarrel with;
say so in the migration comment. Existing revisions are filled in once,
by code, at the first start after the migration.

Use SQLite **FTS5** if the bundled Qt SQLite driver has it (check with a
real `CREATE VIRTUAL TABLE … USING fts5` in a test, don't assume); if not,
`LIKE` over the plain-text column is fast enough at this module's size.
Report which one it ended up as.

## 3. Tests

On temporary databases; no real files outside a `QTemporaryDir`.
- Attachments: add → page has unpublished changes; publish → the
  revision records exactly that version; upload v2 → reading still shows
  v1 until publish; remove → still shown as published until publish, undo
  works; the old revision's history shows v1 after v2 is published.
- Manual space: a page whose only change is an attachment is listed by
  Publish revision… and gets a page revision.
- Compare lists attachment changes; Restore brings back the old
  attachment set into the draft.
- 25 MB limit: refused before writing, nothing half-stored; empty file
  refused.
- Open writes a copy into the program's temp folder, never anywhere else;
  the folder is cleaned.
- Vessel: add/upload/remove refused in the repository on a company space.
- Search: title match; text match in published content; draft text not
  matched; attachment name match; two words both required;
  case-insensitive; results only from spaces this installation can see
  (a vessel never finds another vessel's page). Plain text filled in for
  revisions published before the migration.
- Backup: a backup made with an attachment restores with the attachment
  intact (byte-for-byte).

Follow `CLAUDE.md` §9 on file sizes as before.
