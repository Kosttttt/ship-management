#include "modules/documents/ui/DocumentTreeRow.h"

#include "modules/documents/data/DocumentRevisionStore.h"

#include <QCoreApplication>
#include <QFont>
#include <QTreeWidgetItem>

#include <optional>

namespace {

QString translated(const char* text)
{
    return QCoreApplication::translate("DocumentTreeRow", text);
}

} // namespace

QString DocumentTreeRow::titleOf(const DocumentPage& page, DocumentRevisionStore& revisions)
{
    if (page.hasDraft()) {
        return page.draftTitle;
    }

    // Published: its title is its latest revision's. Asked rather than stored
    // on the page row, because the page row holds only the draft (§4.2).
    std::optional<DocumentPageRevision> published;
    revisions.latestPageRevision(page.id, &published);
    return published.has_value() ? published->title : page.draftTitle;
}

void DocumentTreeRow::decorate(QTreeWidgetItem* item, const DocumentPage& page,
                               const QString& title, bool unpublished)
{
    if (item == nullptr) {
        return;
    }

    item->setText(0, title);

    // §5: a small marker for an unpublished change, so somebody scanning the
    // tree can see what is still in draft without opening pages.
    if (unpublished) {
        item->setText(0, title + QStringLiteral(" •"));
        item->setToolTip(0, translated("Has unpublished changes"));
    }

    // §6.3: struck through until the manual's next revision removes it.
    if (page.withdrawPending) {
        QFont font = item->font(0);
        font.setStrikeOut(true);
        item->setFont(0, font);
        item->setToolTip(0, translated("To be withdrawn in the next revision"));
    }
}
