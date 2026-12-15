#include "modules/documents/domain/DocumentWords.h"

#include <QCoreApplication>

namespace {

QString translated(const char* text)
{
    return QCoreApplication::translate("DocumentWords", text);
}

// Whether this kind's children are sections. A File document has no children
// at all; "page" is the harmless answer for it, because nothing asks.
bool sectionsNotPages(SpaceKind kind)
{
    return kind == SpaceKind::Manual;
}

} // namespace

QString DocumentWords::child(SpaceKind kind)
{
    return sectionsNotPages(kind) ? translated("section") : translated("page");
}

QString DocumentWords::childPlural(SpaceKind kind)
{
    return sectionsNotPages(kind) ? translated("sections") : translated("pages");
}

QString DocumentWords::childCapitalised(SpaceKind kind)
{
    return sectionsNotPages(kind) ? translated("Section") : translated("Page");
}

QString DocumentWords::childCount(SpaceKind kind, int count)
{
    if (count == 1) {
        return sectionsNotPages(kind) ? translated("1 section") : translated("1 page");
    }
    return sectionsNotPages(kind) ? translated("%1 sections").arg(count)
                                  : translated("%1 pages").arg(count);
}

QString DocumentWords::grandChild(SpaceKind kind)
{
    // "child page" rather than "subpage": it is what the module has called it
    // since step 1, and a collection's pages are a flat list often enough
    // that "subpage" would read as a new idea.
    return sectionsNotPages(kind) ? translated("subsection") : translated("child page");
}

QString DocumentWords::grandChildCapitalised(SpaceKind kind)
{
    return sectionsNotPages(kind) ? translated("Subsection") : translated("Child page");
}

QString DocumentWords::kind(SpaceKind kind)
{
    switch (kind) {
    case SpaceKind::Manual:
        return translated("manual");
    case SpaceKind::Collection:
        return translated("collection");
    case SpaceKind::File:
        return translated("file document");
    case SpaceKind::Unset:
        break;
    }
    return translated("document");
}

QString DocumentWords::kindCapitalised(SpaceKind kind)
{
    switch (kind) {
    case SpaceKind::Manual:
        return translated("Manual");
    case SpaceKind::Collection:
        return translated("Collection");
    case SpaceKind::File:
        return translated("File document");
    case SpaceKind::Unset:
        break;
    }
    return translated("Document");
}

QString DocumentWords::firstChildTitle(SpaceKind kind)
{
    switch (kind) {
    case SpaceKind::Manual:
        return translated("General");
    case SpaceKind::Collection:
        return translated("New page");
    case SpaceKind::File:
    case SpaceKind::Unset:
        break;
    }
    // A File document is the file itself and has no children (§5: "File
    // documents are unchanged").
    return QString();
}

QString DocumentWords::kindExplanation(SpaceKind kind)
{
    switch (kind) {
    case SpaceKind::Manual:
        return translated("Chapters and sections, published together as one revision. "
                          "For an SMS manual or a procedure manual.");
    case SpaceKind::Collection:
        return translated("Pages published one at a time, each with its own revision. "
                          "For circulars, notices, standing orders.");
    case SpaceKind::File:
        return translated("A PDF, Word or other file kept under revision control. "
                          "Not edited here.");
    case SpaceKind::Unset:
        break;
    }
    return QString();
}
