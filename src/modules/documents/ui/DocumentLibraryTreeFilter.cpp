#include "modules/documents/ui/DocumentLibraryTreeFilter.h"

#include <QTreeWidget>
#include <QTreeWidgetItem>

void DocumentLibraryTreeFilter::applyToAll(QTreeWidget* tree) const
{
    apply(tree, m_text);
}

void DocumentLibraryTreeFilter::apply(QTreeWidget* tree, const QString& text)
{
    if (tree == nullptr) {
        return;
    }

    const QString wanted = text.trimmed();
    for (int row = 0; row < tree->topLevelItemCount(); ++row) {
        applyTo(tree->topLevelItem(row), wanted);
    }
}

bool DocumentLibraryTreeFilter::applyTo(QTreeWidgetItem* item, const QString& text)
{
    if (item == nullptr) {
        return false;
    }

    // Children first: whether this row stays depends on them.
    bool anyChildStayed = false;
    for (int row = 0; row < item->childCount(); ++row) {
        anyChildStayed = applyTo(item->child(row), text) || anyChildStayed;
    }

    if (text.isEmpty()) {
        item->setHidden(false);
        return true;
    }

    const bool matches = item->text(0).contains(text, Qt::CaseInsensitive);
    const bool stays   = matches || anyChildStayed;
    item->setHidden(!stays);

    // Opened only to show a match below. A row that matches on its own is
    // left as the reader had it: expanding a whole manual because its title
    // matched would bury the one line they were looking for.
    if (anyChildStayed) {
        item->setExpanded(true);
    }
    return stays;
}
