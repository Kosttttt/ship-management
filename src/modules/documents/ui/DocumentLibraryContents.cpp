#include "modules/documents/ui/DocumentLibraryContents.h"

QString DocumentLibraryContents::nameOf(const DocumentLibraryNode&     node,
                                        const QHash<QString, QString>& pageTitles) const
{
    if (node.isFolder()) {
        for (const DocumentFolder& folder : folders) {
            if (folder.id == node.id) {
                return folder.name;
            }
        }
        return QString();
    }
    if (node.isDocument()) {
        for (const DocumentSpace& document : documents) {
            if (document.id == node.id) {
                return document.name;
            }
        }
        return QString();
    }
    return pageTitles.value(node.id);
}

DocumentSpace DocumentLibraryContents::documentOf(const DocumentLibraryNode& node) const
{
    const QString wanted = node.isPage() ? node.documentId
                                         : (node.isDocument() ? node.id : QString());
    for (const DocumentSpace& document : documents) {
        if (document.id == wanted) {
            return document;
        }
    }
    return DocumentSpace();
}
