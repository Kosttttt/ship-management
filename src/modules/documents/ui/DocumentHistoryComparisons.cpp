#include "modules/documents/ui/DocumentHistoryComparisons.h"

#include "modules/documents/data/DocumentAttachmentSets.h"
#include "modules/documents/ui/DocumentRevisionDialog.h"

#include <QCoreApplication>
#include <QInputDialog>
#include <QMessageBox>

#include <algorithm>

namespace {

QString translated(const char* text)
{
    return QCoreApplication::translate("DocumentHistoryDialog", text);
}

} // namespace

DocumentHistoryComparisons::DocumentHistoryComparisons(DocumentAttachmentSets& sets,
                                                       DocumentImageStore&     images,
                                                       QWidget*                parent)
    : m_sets(sets)
    , m_images(images)
    , m_parent(parent)
{
}

void DocumentHistoryComparisons::compare(const DocumentPageRevision& older,
                                         const DocumentPageRevision& newer)
{
    // Which files differ between the two, listed under the legend (§1.2).
    QList<DocumentAttachmentSets::Change> attachmentChanges;
    if (!m_sets.changesBetween(older.id, newer.id, &attachmentChanges)) {
        QMessageBox::warning(m_parent, translated("Could not read the revisions' files"),
                             m_sets.errorString());
        return;
    }

    // The legend's wording lives in the dialog that shows it, so the Record
    // of Revisions says it the same way.
    DocumentRevisionDialog* dialog = DocumentRevisionDialog::compareRevisions(
        older, newer, m_images, m_parent, attachmentChanges);
    dialog->exec();
    dialog->deleteLater();
}

void DocumentHistoryComparisons::compareWithPrevious(const Entries&    entries,
                                                     const QList<int>& rows)
{
    if (rows.size() != 1 || rows.first() + 1 >= entries.size()) {
        return;
    }
    // Newest first, so the one after it in the list is the one before it in
    // time.
    compare(entries.at(rows.first() + 1).revision, entries.at(rows.first()).revision);
}

void DocumentHistoryComparisons::compareWithAnother(
    const Entries& entries, QList<int> rows,
    const std::function<QString(const DocumentHistoryReader::PageHistoryEntry&)>& describe)
{
    if (rows.size() == 1) {
        // One picked, so ask for the other (§2: "Compare… (pick any two)").
        QStringList labels;
        QList<int>  choices;
        for (int row = 0; row < entries.size(); ++row) {
            if (row == rows.first()) {
                continue;
            }
            labels.append(describe(entries.at(row)));
            choices.append(row);
        }
        if (labels.isEmpty()) {
            return;
        }

        bool          accepted = false;
        const QString chosen   = QInputDialog::getItem(m_parent, translated("Compare"),
                                                       translated("With which revision?"),
                                                       labels, 0, false, &accepted);
        if (!accepted) {
            return;
        }
        const int index = labels.indexOf(chosen);
        if (index < 0) {
            return;
        }
        rows.append(choices.at(index));
        std::sort(rows.begin(), rows.end());
    }

    if (rows.size() != 2) {
        return;
    }
    // The table is newest first, so the later row is the older revision.
    compare(entries.at(rows.at(1)).revision, entries.at(rows.at(0)).revision);
}
