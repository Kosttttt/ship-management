#pragma once

#include "modules/documents/domain/DocumentSpace.h"

#include <QIcon>
#include <QString>

// **Icons for the four kinds of thing in the library tree**
// (documents-discoverability-spec.md §4): folder, Manual, Collection, File.
//
// They replace the text prefixes `[M]` `[C]` `[F]` the tree used to carry. A
// prefix is read before the name and means nothing until somebody explains
// it; an icon is read beside the name and can be given a tooltip that says
// what it is.
//
// §4: "Qt standard icons where suitable, small drawn ones otherwise — no new
// image library." A folder and a file have obvious standard icons. A manual
// and a collection do not — nothing in QStyle means "book" or "stack" — so
// those two are drawn here with QPainter, at the size the tree asks for.
// Drawn rather than added as .png files so there is nothing to ship, nothing
// to scale wrongly on a high-DPI screen, and no new dependency.
namespace DocumentKindIcons {

QIcon folder();
QIcon forKind(SpaceKind kind);

// What the icon's tooltip says: "Manual · Rev 4", "Collection", "File
// document · Rev 2", "Folder" (§4). The revision is left out when there is
// none, rather than shown as "Rev 0", because a document that has never been
// published has no revision to name.
QString tooltipFor(SpaceKind kind, int revision);
QString folderTooltip();

} // namespace DocumentKindIcons
