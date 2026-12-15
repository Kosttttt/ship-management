#pragma once

#include "modules/documents/domain/DocumentSpace.h"

#include <QString>

// **What the children of a document are called**
// (documents-discoverability-spec.md §4).
//
// In a Manual they are **sections**; in a Collection they are **pages**. The
// developer's own words are folders, manuals, sections and files, and §1
// records what came of calling a manual's chapters "pages": he created
// "Office", "Deck manual" and "MLC" as pages inside the SMS manual, because
// that is what the menu offered him.
//
// One place rather than a `kind == Manual ? tr("section") : tr("page")` at
// each of the two dozen call sites — menus, buttons, confirmations, the
// middle column's heading. A word that appears in twenty places and must be
// right in all of them is exactly what a lookup is for, and §8's test
// ("no 'page' in any Manual menu, button or message") can then be satisfied
// by reading this file's callers rather than by hoping.
//
// Plain functions over an enum: no widgets, no SQL (CLAUDE.md §4 rule 1).
// QString is permitted in the domain layer, and translate() needs no widget.
namespace DocumentWords {

// "section" / "page". The lower-case form, for the middle of a sentence.
QString child(SpaceKind kind);

// "sections" / "pages" — the plural with no number in front of it, for "this
// manual has no sections yet".
QString childPlural(SpaceKind kind);

// "Section" / "Page", to begin a sentence or label a button.
QString childCapitalised(SpaceKind kind);

// "3 sections", "1 page" — spelled out rather than through %n, which
// renders as "section(s)" with no translation file loaded, which has caught
// this project twice already.
QString childCount(SpaceKind kind, int count);

// What a child *of a child* is: "subsection" in a manual, "child page" in a
// collection. §3's New ▾ offers "New subsection under '2.1'".
QString grandChild(SpaceKind kind);
QString grandChildCapitalised(SpaceKind kind);

// "manual" / "collection" / "file document" / "document", for the sentences
// that name the thing itself.
QString kind(SpaceKind kind);
QString kindCapitalised(SpaceKind kind);

// **What the first section or page of a brand-new document is called**
// (step4-followups-spec.md §5): "General" in a Manual, "New page" in a
// Collection. Empty for a File document, which has no children.
//
// A new Manual used to arrive empty, so writing the first word took three
// steps — New Manual, then New section, then Edit. It now arrives with one
// section, open for editing with its title selected, and these are the names
// it starts with.
//
// **"General", not "1 General"** (documents-editor-redesign-spec.md §4): the
// number is computed from the section's position and drawn in front of the
// title, so a stored "1 General" would show as "1 1 General" and would be
// wrong the moment a section was inserted above it. The follow-ups round
// wrote the number into the title because nothing computed one yet.
QString firstChildTitle(SpaceKind kind);

// **What choosing this kind means**, for §4's New document dialog
// (documents-polish-before-import-spec.md): two sentences — how it
// publishes, then what it is for.
//
// Here, with the other words, rather than written into the dialog: the
// difference between a Manual and a Collection is a rule of the domain
// (one revision for the whole manual, or one per page), and a sentence
// that explains it belongs beside the word it explains. A tooltip was
// considered and rejected by §4 — "shown in the dialog, not in a tooltip":
// the one moment the reader needs this is the moment they are choosing.
QString kindExplanation(SpaceKind kind);

} // namespace DocumentWords
