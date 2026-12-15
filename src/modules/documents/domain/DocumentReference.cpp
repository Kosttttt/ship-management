#include "modules/documents/domain/DocumentReference.h"

#include <QCoreApplication>

namespace {

QString translated(const char* text)
{
    return QCoreApplication::translate("DocumentReference", text);
}

// "Safety Management Manual (SMM-01)", or just the title when there is no
// number. The brackets are part of the number, so a document without one
// must not carry an empty pair of them.
QString named(const QString& documentTitle, const QString& documentNumber)
{
    const QString title  = documentTitle.trimmed();
    const QString number = documentNumber.trimmed();
    if (number.isEmpty()) {
        return title;
    }
    return translated("%1 (%2)").arg(title, number);
}

} // namespace

QString DocumentReference::text(SpaceKind kind, const QString& documentTitle,
                                const QString& documentNumber, const QString& sectionNumber,
                                const QString& itemTitle)
{
    const QString document = named(documentTitle, documentNumber);
    const QString section  = sectionNumber.trimmed();
    const QString item     = itemTitle.trimmed();

    // A Manual's parts are cited by number, which is the whole point of
    // numbering them.
    if (kind == SpaceKind::Manual && !section.isEmpty()) {
        return QStringLiteral("%1 §%2").arg(document, section);
    }

    // **A Collection or a File has no numbers**, so the name does the work
    // (§2). In quotes, because a title is a phrase and runs into whatever
    // the reader types around it otherwise — and after an em dash rather
    // than a §, which would promise a number that is not there.
    if (!item.isEmpty() && kind != SpaceKind::Manual) {
        return QStringLiteral("%1 — “%2”").arg(document, item);
    }

    // The document itself: its overview, or a Manual page with no number
    // because the document has only just been made.
    return document;
}
