#include "modules/certificates/service/CertificateSearch.h"

#include "modules/certificates/domain/Certificate.h"

#include <QCoreApplication>

namespace {

QString tr(const char* text)
{
    return QCoreApplication::translate("CertificateSearch", text);
}

// The seven fields of one certificate, gathered once per row.
QStringList haystack(const Certificate& certificate)
{
    return {certificate.listNumber, certificate.name, certificate.certificateNumber,
            certificate.issuedBy,   certificate.placeOfIssue,
            certificate.appliesTo,  certificate.notes};
}

} // namespace

QStringList CertificateSearch::fieldNames()
{
    // Reader's words, in the same order as haystack() above. Kept beside it
    // so that adding a field to one without the other is an obvious mistake
    // rather than a quiet one.
    return {tr("No."),       tr("name"),           tr("certificate number"),
            tr("issued by"), tr("place of issue"), tr("applies to"),
            tr("notes")};
}

bool CertificateSearch::matches(const Certificate& certificate, const QString& text)
{
    // Qt::SkipEmptyParts, so two spaces between words are not a third word
    // that nothing can ever match.
    const QStringList words = text.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (words.isEmpty()) {
        return true;
    }

    const QStringList fields = haystack(certificate);

    for (const QString& word : words) {
        bool found = false;
        for (const QString& field : fields) {
            if (field.contains(word, Qt::CaseInsensitive)) {
                found = true;
                break;
            }
        }
        if (!found) {
            // Every word has to be found somewhere, which is what makes a
            // second word narrow the result rather than widen it.
            return false;
        }
    }
    return true;
}
