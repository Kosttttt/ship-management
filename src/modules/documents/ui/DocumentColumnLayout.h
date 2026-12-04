#pragma once

#include <QList>
#include <QObject>

class DocumentAttachmentPanel;
class DocumentLibraryPanel;
class DocumentPageView;
class QSplitter;

// **How the three columns fold, and how they come back**
// (documents-discoverability-spec.md §6).
//
// §1 is why this exists at all: the developer folded the attachments column
// during the step 3b check, the fold was remembered, and there was nothing
// left on screen to undo it. §6 answers that with three rules, and this class
// is all three in one place:
//
//  - folding is a **state**, not a splitter dragged to zero — so a drag that
//    tries to shut a column is read as a fold, which leaves a labelled strip;
//  - the Attachments toggle above the page is a second way to the same
//    column, and shows the same count;
//  - Reset layout puts the default widths back and opens both side panels.
//
// Split from DocumentsWidget for size (CLAUDE.md §9). The seam is a real one:
// the screen owns what each button *does* to the documents, and this owns
// where the columns are.
class DocumentColumnLayout : public QObject
{
    Q_OBJECT

public:
    // Wires everything in its constructor. The widgets are the screen's; this
    // only moves them, so it is parented to the splitter and owns none of
    // them.
    DocumentColumnLayout(QSplitter* splitter, DocumentLibraryPanel* library,
                         DocumentAttachmentPanel* attachments, DocumentPageView* page);

    // §6's Reset layout: the default widths, both side panels open, and the
    // remembered values forgotten — or the next start would put the reader
    // back where they asked not to be.
    void reset();

    // The handles moved. Public because it is the splitter's own report and
    // because §8 asks for "drag-to-zero folds" to be tested, and a test
    // cannot emit QSplitter::splitterMoved from outside the class.
    void columnsResized();

    // §5 of the library spec: the three columns' starting widths, and what
    // reset() puts back.
    static QList<int> defaultWidths();

private:
    QSplitter*               m_splitter    = nullptr;
    DocumentLibraryPanel*    m_library     = nullptr;
    DocumentAttachmentPanel* m_attachments = nullptr;
    DocumentPageView*        m_page        = nullptr;
};
