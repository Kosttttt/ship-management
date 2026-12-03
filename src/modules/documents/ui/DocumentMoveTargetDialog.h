#pragma once

#include "modules/documents/domain/DocumentFolder.h"

#include <QList>
#include <QString>

class QWidget;

// **Move to… / Move to folder…** — which folder of this library to move a
// folder or a document into (document-library-spec.md §5).
//
// Its own file because choosing a folder out of a nested library is a job in
// itself: the list has to be indented to show the nesting, or a library with
// "General" under both Drawings and Hull offers two identical lines; and a
// folder must not be offered itself or any folder beneath it, or the move
// would cut that branch off the tree.
//
// **It leaves nothing out as a rule.** Hiding a folder's own descendants is
// presentation — the repository refuses the move as well
// (DocumentFolderMoves::moveTo), and that refusal is the rule.
namespace DocumentMoveTargetDialog {

struct Choice {
    bool    accepted = false;
    QString folderId; // empty = the top level of the library
};

// `excludeId` is the folder being moved, so it and its descendants are left
// out. Empty when a document is being moved, which has no descendants among
// the folders and so may go anywhere.
Choice ask(QWidget* parent, const QString& title, const QList<DocumentFolder>& folders,
           const QString& excludeId);

} // namespace DocumentMoveTargetDialog
