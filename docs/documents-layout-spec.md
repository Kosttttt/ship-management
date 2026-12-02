# Documents: unpublished-changes fix, and a Confluence-like layout

Version 1.0. From the developer's on-screen check of Documents step 3 and
his request to rearrange the screen. Two parts, **committed separately,
§1 first**.

---

## 1. Bug: a file-only change isn't seen as an unpublished change

### 1.1 What the developer saw

- Adding a file to page 1.2: **no "This page has unpublished changes"
  bar**, no marker in the tree.
- Publish revision… listed 1.2 as changed (correct), but its **Compare
  button did nothing**.

### 1.2 Cause — one question asked three different ways

"Does this page have unpublished changes?" is answered with
`page.hasDraft()` — **text only** — in:
- `DocumentPageView::updateBar()` → no bar;
- `DocumentTreePanel` (the ● marker and its tooltip) → no marker;
- `DocumentPageView`: the Collection page's **Publish** button is enabled
  only on `hasDraft()` → **a Collection page whose only change is a file
  can't be published at all** (not yet hit, same cause);
- `DocumentHistoryActions::compareDraftWithPublished()` returns
  **silently** when there is no text draft → Compare does nothing.

Meanwhile `DocumentPublisher::pendingChanges()` already counts attachment
changes — so the publish list was right and everything around it wrong.

### 1.3 Fix

- **One** answer, in the service layer: "has unpublished changes" = a text
  draft **or** any pending attachment change (added, new version, to be
  removed) — the same rule `pendingChanges()` uses, shared, not copied.
  Every place in §1.2 asks it.
- **Compare with published** for a page with no text draft compares the
  published text with itself (no text marks) and shows the attachment
  changes in the legend — "Text unchanged · SM 73.docx v1 → v2".
- **Nothing in this module fails silently.** Any Compare / History /
  Publish path that finds nothing to do says so in a message.

### 1.4 Tests

UI-level, because §1.2's mistakes all passed repository tests: a page
whose only change is an added file → the bar is visible, the tree marker
is there, a Collection page's Publish is enabled and publishes, Compare
from the bar **and** from the Manual publish dialog opens and its legend
names the file. Prove each fails on the current code first.

Ship §1 on its own: tests, clean rebuild, redeploy, commit, push. Then §2.

---

## 2. Layout — like Confluence: the page gets the window

### 2.1 What the developer asked for

A big reading area; the tools moved up; search at the top right; the left
column of Vessels / Certificates / Documents / Settings replaced by a
drop-down next to the vessel selector, so that space is used for work.

### 2.2 The main window (all modules)

```
[Documents ▾]  [Vessel: V TRE ▾]   ⚠ 90 certificates need attention · 4 vessels ▾   🔍 Search…
```

- **Section drop-down** at the top left replaces the sidebar list:
  Vessels (or the vessel's own page on a VESSEL installation), each module
  by `displayName()`, Settings. The certificates count the sidebar used to
  show stays on its entry: "Certificates (90)".
- **Vessel selector** beside it, shown only when the current section uses
  it. New `IModule` virtual, **non-pure, default `true`**:
  `virtual bool usesVesselSelector() const { return true; }` —
  `DocumentsModule` returns `false` (spaces cover vessels);
  `CertificatesModule` **is not changed** (`CLAUDE.md` §7).
- **Attention line** at the right replaces the startup banner: one line,
  **always current** (recomputed whenever the badge is today), e.g.
  "⚠ 90 certificates need attention · 4 vessels". Hidden when nothing
  needs attention. Clicking opens the same per-vessel list with **View**
  buttons as today's banner, as a drop-down panel; View does exactly what
  it does now. It stays one line at start-up — the "show at start-up"
  part of the alerts spec is met by it always being there.
- **Module header area** at the far right: new `IModule` virtual, non-pure,
  default `nullptr`: `virtual QWidget* createHeaderWidget(QWidget* parent)`.
  Documents returns its **search box**; Certificates nothing. Shown only
  while that module is the current section.

### 2.3 The Documents screen

- **Left (narrow, full height):** a **Space** drop-down at the top
  (company spaces, then vessel spaces), and under it the **page tree**
  using all the remaining height. **Right-click** a page: New page here,
  New child page, Move up, Move down, Move to…, Delete / Withdraw, Undo
  withdraw. Right-click empty tree area: New page. A small `[+]` button
  beside the Space drop-down for New page, and a `[⋯]` menu for the space:
  New space…, Rename…, Delete… (office only).
- **Search results** (from the box at the top right) replace the tree in
  the left panel, with Clear — as today, just fed from the new box.
- **Right — toolbar row** above the page: Edit, History, and per space
  kind: **Publish** (Collection page) or **Publish revision…** and
  **Revisions…** (Manual space). The unpublished-changes bar sits just
  under the breadcrumb.
- **Right — the page:** breadcrumb and revision line, then the content,
  taking all the height left.
- **Attachments** below a draggable divider, as a foldable section
  "▸ Attachments (2)", folded when the page has none. Its buttons become
  Add file plus a `[⋯]` menu (Upload new version, Open, Save as, Versions,
  Remove) and the same on right-click of a row.
- **Every divider is a `QSplitter`; its position is remembered** in
  `QSettings`, like `TableHeaderSettings`.

### 2.4 Dialogs

History, Record of Revisions, Publish revision, Versions, Compare: open at
about 70 % of the main window, resizable, **size remembered** in
`QSettings`.

### 2.5 Not changed

Behaviour of anything — this is placement. Certificates' own screen is
untouched apart from gaining the width the sidebar used.

### 2.6 Tests

- The section drop-down lists the same sections the sidebar did, in the
  same order, and switches the screen; the certificates count appears on
  its entry and updates.
- Vessel selector visible in Certificates, hidden in Documents;
  `CertificatesModule` unchanged (compile-level: it doesn't override the
  new virtuals).
- Attention line: hidden when nothing needs attention; text and the
  per-vessel list match what the old banner listed; View drills down as
  before. **Existing alert tests may need changes** because the banner
  widget is gone — list every changed assertion with the reason; the
  behaviour they protect must still be tested.
- Documents: search box appears in the header only on Documents;
  right-click menu actions do what the old buttons did; splitter state
  and dialog size restore after a restart (throwaway settings file).

Follow `CLAUDE.md` §9 on file sizes. Clean rebuild, redeploy, commit, push.
