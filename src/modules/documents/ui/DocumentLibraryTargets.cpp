#include "modules/documents/ui/DocumentLibraryTargets.h"

#include <QCoreApplication>

QString DocumentLibraryTargets::folderLabel() const
{
    if (folderName.isEmpty()) {
        // §3's "nothing selected → top of the library", said in words rather
        // than left as an empty pair of quotes.
        return QCoreApplication::translate("DocumentLibraryTargets", "the top of the library");
    }
    return QCoreApplication::translate("DocumentLibraryTargets", "'%1'").arg(folderName);
}

DocumentLibraryTargets DocumentLibraryTargets::forSelection(
    const DocumentLibraryNode& node, const DocumentLibraryTreeBuilder::Contents& contents,
    const QHash<QString, QString>& pageTitles)
{
    DocumentLibraryTargets targets;

    // A folder selected: everything new goes inside it, and no document is
    // in play, so no section item will be offered.
    if (node.isFolder()) {
        targets.folderId = node.id;
        for (const DocumentFolder& folder : contents.folders) {
            if (folder.id == node.id) {
                targets.folderName = folder.name;
                break;
            }
        }
        return targets;
    }

    // A document or one of its sections: the document is the one the
    // selection is in, and folders and documents go beside it — into the
    // folder that holds it.
    const DocumentSpace document = contents.documentOf(node);
    if (!document.id.isEmpty()) {
        targets.documentId         = document.id;
        targets.documentName       = document.name;
        targets.documentKind       = document.kind;
        targets.documentIsArchived = document.isArchived();

        targets.folderId = document.folderId;
        for (const DocumentFolder& folder : contents.folders) {
            if (folder.id == document.folderId) {
                targets.folderName = folder.name;
                break;
            }
        }
    }

    // Only a section gives a subsection somewhere to go.
    if (node.isPage()) {
        targets.sectionId   = node.id;
        targets.sectionName = pageTitles.value(node.id);
    }

    return targets;
}
