#pragma once

#include "modules/documents/ui/DocumentLibraryTreeBuilder.h"

#include <QHash>
#include <QString>
#include <QStringList>

// The breadcrumb above the middle column: "SMS › Office › Deck Manual › 2.1"
// (document-library-spec.md §5).
//
// Split from DocumentLibraryTree for size (CLAUDE.md §9). It is also the one
// piece of that panel that is pure list walking — three chains upwards,
// through pages, then the document, then the folders — so it is a free
// function over what the tree has already loaded, with no widgets in it at
// all.
namespace DocumentLibraryTrail {

// Reads from the library's top down to whatever is selected. An empty list
// when nothing is.
QStringList forNode(const DocumentLibraryNode&                 node,
                    const DocumentLibraryTreeBuilder::Contents& contents,
                    const QHash<QString, QString>&             pageTitles);

} // namespace DocumentLibraryTrail
