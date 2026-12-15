#pragma once

#include "modules/documents/domain/DocumentSpace.h"

#include <QString>

// **How to cite a part of a document in writing**
// (documents-polish-before-import-spec.md §2).
//
//     Safety Management Manual (SMM-01) §4.3.2
//
// A DPA writing an email says "see SMM §4.3.2". Until now the program drew
// that number beside the heading and gave no way to get it out, so it was
// retyped — and retyped wrong.
//
// One function, here in the domain, because four places ask for it: the
// right-click menu in the editor, in Preview, in the reading view, and on a
// row of the library tree (`CLAUDE.md` §4 rule 1 — the menus only ask).
namespace DocumentReference {

// `documentTitle` is the document's own name, `documentNumber` its number
// or empty, and `sectionNumber` the computed number of the part being cited
// — "4.3" for a section, "4.3.2" for a heading inside it — or empty for the
// document as a whole.
//
// `itemTitle` is used only where there is no number to cite: a Collection
// page or a File document, which §2 asks to read
//
//     Circulars (CIR) — "Ballast water exchange"
//
// because a circular is found by its name and never by a number.
QString text(SpaceKind kind, const QString& documentTitle, const QString& documentNumber,
             const QString& sectionNumber, const QString& itemTitle);

} // namespace DocumentReference
