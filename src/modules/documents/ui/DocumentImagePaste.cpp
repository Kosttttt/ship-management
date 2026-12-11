#include "modules/documents/ui/DocumentImagePaste.h"

#include "modules/documents/data/DocumentImageStore.h"
#include "modules/documents/ui/DocumentRichEdit.h"

#include <QByteArray>
#include <QImage>
#include <QLatin1String>
#include <QRegularExpression>

DocumentImagePaste::DocumentImagePaste(DocumentImageStore& images)
    : m_images(images)
{
}

QString DocumentImagePaste::storedReference(const QImage& image, QString* error)
{
    QString imageId;
    if (!m_images.store(image, &imageId)) {
        if (error != nullptr) {
            *error = m_images.errorString();
        }
        return QString();
    }
    return QStringLiteral("%1:%2")
        .arg(QLatin1String(DocumentRichEdit::imageScheme()), imageId);
}

QString DocumentImagePaste::importDataUriImages(const QString& html)
{
    // `<img src="data:image/png;base64,…">`, which is how a web page and a
    // recent Word both put a picture on the clipboard.
    static const QRegularExpression pattern(
        QStringLiteral("src=\"data:(image/[A-Za-z0-9.+-]+);base64,([^\"]+)\""),
        QRegularExpression::CaseInsensitiveOption);

    QString result     = html;
    int     searchFrom = 0;

    while (true) {
        const QRegularExpressionMatch match = pattern.match(result, searchFrom);
        if (!match.hasMatch()) {
            break;
        }

        const QByteArray encoded = QByteArray::fromBase64(match.captured(2).toLatin1());

        QString imageId;
        if (!m_images.storeEncoded(encoded, &imageId)) {
            // Not a picture this program can read. The reference is left
            // alone rather than rewritten: it will draw as a missing image,
            // which is honest, and nothing else about the paste is lost.
            searchFrom = match.capturedEnd();
            continue;
        }

        const QString replacement =
            QStringLiteral("src=\"%1:%2\"")
                .arg(QLatin1String(DocumentRichEdit::imageScheme()), imageId);
        result.replace(match.capturedStart(), match.capturedLength(), replacement);
        searchFrom = match.capturedStart() + replacement.size();
    }
    return result;
}
