#pragma once

#include "modules/documents/data/DocumentHistoryReader.h"

#include <QList>
#include <QString>

#include <functional>

class DocumentAttachmentSets;
class DocumentImageStore;
class QWidget;

// **Compare with previous and Compare…** from one page's history
// (document-history-spec.md §2, document-attachments-search-spec.md §1.2).
//
// Split out of DocumentHistoryDialog, which reached 322 lines before the
// Superseded column of document-control-register-spec.md §3.4 was added to
// it (CLAUDE.md §9). This is the piece that came away whole: it needs the
// list of revisions, the two stores a comparison reads, and a parent to open
// the comparison over.
//
// It holds no state of its own. The dialog keeps the list and the selection,
// because the selection is what its buttons are greyed from.
class DocumentHistoryComparisons
{
public:
    DocumentHistoryComparisons(DocumentAttachmentSets& sets, DocumentImageStore& images,
                               QWidget* parent);

    using Entries = QList<DocumentHistoryReader::PageHistoryEntry>;

    // Two revisions of the page, older on the left of the legend whichever
    // way round they were picked.
    void compare(const DocumentPageRevision& older, const DocumentPageRevision& newer);

    // The selected revision against the one published before it. `rows` is
    // newest first, as the table is ordered.
    void compareWithPrevious(const Entries& entries, const QList<int>& rows);

    // §2: "Compare… (pick any two)". With one row selected it asks which
    // other; with two, it compares them. `describe` labels each choice the
    // way the dialog labels it elsewhere, so the list reads the same.
    void compareWithAnother(const Entries& entries, QList<int> rows,
                            const std::function<QString(
                                const DocumentHistoryReader::PageHistoryEntry&)>& describe);

private:
    DocumentAttachmentSets& m_sets;
    DocumentImageStore&     m_images;
    QWidget*                m_parent = nullptr;
};
