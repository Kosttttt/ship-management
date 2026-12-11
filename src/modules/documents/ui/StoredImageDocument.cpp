#include "modules/documents/ui/StoredImageDocument.h"

#include "modules/documents/data/DocumentImageStore.h"

#include <QByteArray>
#include <QImage>
#include <QUrl>
#include <QVariant>

namespace {

const char* const kImageScheme = "doc-image";

} // namespace

const char* StoredImageDocument::scheme()
{
    return kImageScheme;
}

StoredImageDocument::StoredImageDocument(DocumentImageStore& images, QObject* parent)
    : QTextDocument(parent)
    , m_images(images)
{
}

QVariant StoredImageDocument::loadResource(int type, const QUrl& name)
{
    if (type == QTextDocument::ImageResource
        && name.scheme() == QLatin1String(kImageScheme)) {
        const QByteArray bytes = m_images.load(name.path());
        if (bytes.isEmpty()) {
            // A page referring to a picture that is not there draws as a
            // missing image. Far better than refusing to show the page: the
            // text is what the manual is for.
            return QVariant();
        }
        QImage image;
        image.loadFromData(bytes);
        return image;
    }
    return QTextDocument::loadResource(type, name);
}
