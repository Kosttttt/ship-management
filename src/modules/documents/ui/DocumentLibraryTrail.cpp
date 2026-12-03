#include "modules/documents/ui/DocumentLibraryTrail.h"

namespace {

// The folder names from the library's top down to `folderId`, which is walked
// upwards and prepended, so the result reads downwards.
//
// The step limits here and below guard against a cycle that a half-applied
// write or a future sync could leave behind. A loop would hang the window,
// and a short breadcrumb is a far better failure than that.
void prependFolders(QStringList* trail, QString folderId,
                    const QList<DocumentFolder>& folders)
{
    for (int guard = 0; guard < 100 && !folderId.isEmpty(); ++guard) {
        const DocumentFolder* found = nullptr;
        for (const DocumentFolder& folder : folders) {
            if (folder.id == folderId) {
                found = &folder;
                break;
            }
        }
        if (found == nullptr) {
            return;
        }
        trail->prepend(found->name);
        folderId = found->parentId;
    }
}

void prependPages(QStringList* trail, QString pageId, const QList<DocumentPage>& pages,
                  const QHash<QString, QString>& pageTitles)
{
    for (int guard = 0; guard < 1000 && !pageId.isEmpty(); ++guard) {
        const DocumentPage* found = nullptr;
        for (const DocumentPage& page : pages) {
            if (page.id == pageId) {
                found = &page;
                break;
            }
        }
        if (found == nullptr) {
            return;
        }
        trail->prepend(pageTitles.value(found->id, found->draftTitle));
        pageId = found->parentId;
    }
}

const DocumentSpace* documentWithId(const QList<DocumentSpace>& documents, const QString& id)
{
    for (const DocumentSpace& document : documents) {
        if (document.id == id) {
            return &document;
        }
    }
    return nullptr;
}

} // namespace

QStringList
DocumentLibraryTrail::forNode(const DocumentLibraryNode&                 node,
                             const DocumentLibraryTreeBuilder::Contents& contents,
                             const QHash<QString, QString>&             pageTitles)
{
    QStringList trail;

    if (node.isNone()) {
        return trail;
    }

    // A folder's trail is the folders alone — itself included, since
    // prependFolders() starts at the folder it is given. There is no
    // document above a folder.
    if (node.isFolder()) {
        prependFolders(&trail, node.id, contents.folders);
        return trail;
    }

    // A page: itself and its ancestors, then the document it is in, then the
    // folders above that.
    const QString documentId = node.isPage() ? node.documentId : node.id;

    if (node.isPage()) {
        prependPages(&trail, node.id, contents.pages, pageTitles);
    }

    const DocumentSpace* document = documentWithId(contents.documents, documentId);
    if (document == nullptr) {
        return trail;
    }

    trail.prepend(document->name);
    prependFolders(&trail, document->folderId, contents.folders);
    return trail;
}
