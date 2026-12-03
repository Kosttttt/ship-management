#include "modules/documents/ui/DocumentMoveTargetDialog.h"

#include <QCoreApplication>
#include <QInputDialog>
#include <QStringList>

namespace {

// How deep the folder is, and whether it sits beneath `excludeId`. Walked
// upwards on a list already in memory, which is a handful of steps.
//
// The step limit guards against a cycle a half-applied write or a future sync
// could leave behind: a loop here would hang the window, and leaving one
// folder out of a list is a far better failure.
bool depthOf(const QList<DocumentFolder>& folders, const DocumentFolder& folder,
             const QString& excludeId, int* depth)
{
    *depth          = 0;
    QString current = folder.parentId;

    for (int guard = 0; guard < 100 && !current.isEmpty(); ++guard) {
        if (current == excludeId) {
            return false; // beneath the folder being moved
        }
        ++*depth;

        const DocumentFolder* parent = nullptr;
        for (const DocumentFolder& candidate : folders) {
            if (candidate.id == current) {
                parent = &candidate;
                break;
            }
        }
        if (parent == nullptr) {
            break;
        }
        current = parent->parentId;
    }
    return true;
}

} // namespace

DocumentMoveTargetDialog::Choice
DocumentMoveTargetDialog::ask(QWidget* parent, const QString& title,
                              const QList<DocumentFolder>& folders, const QString& excludeId)
{
    // The top level first, which is where something goes when it should not
    // be inside anything.
    QStringList    names{QCoreApplication::translate("DocumentMoveTargetDialog",
                                                  "(top level of the library)")};
    QList<QString> ids{QString()};

    for (const DocumentFolder& folder : folders) {
        if (folder.id == excludeId) {
            continue; // never offered itself
        }

        int depth = 0;
        if (!depthOf(folders, folder, excludeId, &depth)) {
            continue;
        }

        names.append(QString(depth * 4, QLatin1Char(' ')) + folder.name);
        ids.append(folder.id);
    }

    bool          accepted = false;
    const QString chosen   = QInputDialog::getItem(
        parent, title, QCoreApplication::translate("DocumentMoveTargetDialog", "Move it into:"),
        names, 0, false, &accepted);

    Choice choice;
    choice.accepted = accepted;
    if (!accepted) {
        return choice;
    }

    const int index = names.indexOf(chosen);
    if (index < 0) {
        choice.accepted = false;
        return choice;
    }
    choice.folderId = ids.at(index);
    return choice;
}
