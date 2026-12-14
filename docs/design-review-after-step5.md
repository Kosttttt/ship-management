# Design review — the Documents module as it stands

Written 14 December 2026, after step 5 and the two rounds of fixes that
followed the on-screen checks. This is an opinion, not a specification.
Nothing here has been agreed; it is written so the developer can decide
what, if anything, becomes a spec.

The question asked was: *is the general design all right, and can it be
made friendlier?* Short answer: **the design is sound and the model
underneath it is the right one.** The friendliness gaps that remain are
small in code and large in daily use — with one exception, which is a
real risk rather than a nicety.

---

## 1. What is genuinely good, and worth not losing

These are said first because they are unusual, and because the temptation
in later steps will be to trade them away for speed.

**The words follow the document.** A Manual talks about sections, a
Collection about pages, everywhere — menus, dialogs, the save guard, the
outline panel. Most commercial software does not bother. It also pays for
itself: two of the four bugs found on screen were *word* bugs, and they
were findable precisely because the rule is explicit enough to violate.

**Computed section numbers plus an outline that follows the cursor.**
This is exactly the right model for procedures. A procedure is referred
to by its number, and the number is a consequence of where the text sits,
not something a person maintains. Numbering it by hand is how real
manuals end up with two section 4.3s.

**One read behind the badge, the banner and the register.** The review
alert provider counts through the same `DocumentRegisterReader` the
register draws from, so the three can never disagree about whether a
document is due. That is the kind of thing that is cheap now and
impossible to retrofit after three screens have each grown their own
query.

**No edit mode.** Right call, and the autosave that came with it is the
difference between a tool people trust and a tool people copy into Word
first.

**`--data-dir` and the throwaway-folder rule.** Worth keeping even when
it feels like ceremony.

---

## 2. The one real risk: a draft has no history

Ranked first because it is not a friendliness issue.

`DocumentAutosave` writes the draft three seconds after the last change,
and flushes on leaving the page, the document, the module or the window.
That solved losing work by clicking away, which is what it was built for.

But the draft is now the **only** copy of unpublished text, and nothing
keeps what it replaced:

- Published text is safe — `document_page_revision` holds every revision,
  and history, compare and restore work on them.
- Draft text is not. Select a section, paste the wrong thing, wait three
  seconds, click another section: the draft is written, the editor is
  destroyed, and `QTextDocument`'s undo stack goes with it. `Ctrl+Z`
  cannot reach back past the page switch, and there is no revision to
  restore, because nothing was published.

The person most likely to hit this is the one writing a manual at sea for
the first time, on a laptop, with the window too small — exactly the
person least able to retype it.

**Recommendation.** Keep a small number of timestamped draft snapshots
per page — three or five, rolling — and offer them where history already
lives ("earlier drafts", above the published revisions). The storage is
trivial, the screen already exists, and it turns the module's one
remaining way to lose work into an inconvenience.

This is the one item on the list I would do before step 6.

---

## 3. Where the friendliness is actually missing

### 3.1 There is no way to cite a clause

A DPA writing an email says "see SMM §4.3.2". The module computes that
number and draws it beside the heading, but there is no way to get it
out: no copy, no right-click, nothing. The reader retypes it, and
retypes it wrong.

**Recommendation.** Right-click a heading → **Copy reference**, giving
something like `Safety Management Manual (SMM-01) §4.3.2`. The document
number, the title and the computed number are all already on screen when
the menu opens. Perhaps twenty lines of code, and it will be used every
day.

### 3.2 Nothing gives the document the full width

Panels fold, individually, and remember it — the attachment panel and
the outline both do this properly. But folding three things one at a
time is not the same as *reading*. On a 15" laptop the procedure itself
gets the narrowest column on the screen, between a tree and a panel.

**Recommendation.** One toggle — a button in the page header and a
shortcut — that hides the library tree and the side panels together and
gives the text the window, remembered like the folds are. Reading a
procedure on watch is the single most common thing anyone will do in
this module, and it currently has no affordance of its own.

### 3.3 "Collection" and "folder" look the same and are not

In the tree, a folder and a Collection are both things you expand to find
documents or pages inside. They differ in something invisible: a Manual
or Collection *is* a document with a number and revisions, and a folder
is only a place. Worse, the two kinds of document differ in how
publishing works — a Manual publishes as a whole, a Collection page by
page — and nothing at the moment of choosing says so.

The person creating their first document has to pick between three kinds
from a menu, with no explanation.

**Recommendation.** Make "New document" a small dialog that says, in one
line each, what the three kinds do:

- **Manual** — chapters and sections, published together as one
  revision. For an SMS manual, a procedure manual.
- **Collection** — pages published one at a time, each with its own
  revision. For circulars, notices, standing orders.
- **File** — a PDF or Word file kept under revision control, not edited
  here.

That is three sentences of text and it removes the one decision in the
module a new user cannot reason about.

### 3.4 "What is due" is answered; "what changed" is not

The review alerts, the attention line and the register's *Review due*
filter together answer **what needs me**, and answer it well. Nothing
answers **what changed since I last looked** — which is the other half of
the same question, and the one a crew member asks when a package arrives
from the office, and an auditor asks about the last twelve months.

This belongs with step 9 (distribution and acknowledgement) rather than
being pulled forward. It is noted here only to make one point: every
revision already carries an effective date and a change type, which is
enough to build it. **No new columns are needed**, so step 9 should not
invent any.

---

## 4. One thing to decide before step 7, not during it

Step 7 brings printing: page *x* of *y*, List of Effective Pages, change
bars, Record of Revisions.

The editor is a continuous `QTextDocument`. It has no pages, and making
a `QTextEdit` paginate the way the printed output will is a large amount
of work for a small gain — and it would be a second layout engine to
keep in step with the first.

**Recommendation.** Decide now that the editor is *not* page-exact and
that the print preview is the authority, and say so once in the UI
rather than leaving the reader to discover that the page numbers they saw
while writing were not real. Trying to do it the other way round is the
sort of choice that is hard to reverse after a step is built on it.

---

## 5. A structural caution

The splitting rule in `CLAUDE.md` §9 has worked — the module is readable,
and the seams are mostly in the right places. But the **library screen**
is still accumulating: filter, drops, menus, reading, the trail, and now
repairing its own selection after a rebuild. `DocumentLibraryTree.cpp` is
346 lines, over the guideline, and it is over it because of what it
*does*, not because of a long function.

Before step 6 adds Word import to the same screen, it is worth one
deliberate pass on it — not a general tidy-up, but asking which of those
six jobs is really the tree's.

---

## 6. If only three things were done

In order:

1. **Draft snapshots** (§2) — the only item here that prevents lost work.
2. **Copy reference** (§3.1) — smallest change, most daily use.
3. **Reading mode** (§3.2) — the most common action has no affordance.

§3.3 and §4 are decisions rather than work, and cost nothing to settle
early.
