#pragma once

#include <QTextDocument>

class DocumentImageStore;

// A QTextDocument that resolves this module's picture references.
//
// Qt asks the document for any resource its content names, which is the one
// place a stored picture can be turned into bytes without the editor having
// to find and replace them itself.
//
// In a file of its own because DocumentRichEdit had reached 363 lines
// (documents-editor-fixes-spec.md §4; CLAUDE.md §9's ~300). It is also where
// the `doc-image:` scheme is defined, which is the thing both the editor and
// the paste helper name — so it now has one home rather than being a
// constant in the editor's own .cpp that two other files reach for through
// an accessor.
class StoredImageDocument : public QTextDocument
{
public:
    // The URL scheme of a stored picture: `doc-image:<image id>`.
    static const char* scheme();

    StoredImageDocument(DocumentImageStore& images, QObject* parent = nullptr);

protected:
    QVariant loadResource(int type, const QUrl& name) override;

private:
    DocumentImageStore& m_images;
};
