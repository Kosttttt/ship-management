#pragma once

#include <QObject>

class DocumentAttachmentActions;
class DocumentAttachmentPanel;
class DocumentDetailPresenter;

// **What each button of the Attachments column does**
// (document-attachments-search-spec.md §1.1, §1.2).
//
// Every one of them acts on the page that is open, asks
// DocumentAttachmentActions to do the work, and — when something changed —
// has the screen re-read itself, because attaching a file changes the page's
// unpublished-changes bar as much as editing its text does.
//
// Split out of DocumentsWidget, which reached 320 lines when the document
// control register was wired into it (CLAUDE.md §9). This is the piece that
// came away whole: it needs the panel, the actions and the current page, and
// nothing else on the screen.
class DocumentAttachmentWiring : public QObject
{
    Q_OBJECT

public:
    // Connects everything in its constructor; there is nothing to call
    // afterwards.
    DocumentAttachmentWiring(DocumentAttachmentPanel*   panel,
                             DocumentAttachmentActions* actions,
                             DocumentDetailPresenter*   presenter, QObject* parent = nullptr);

signals:
    // Something was written, so the tree and the two right-hand columns are
    // stale.
    void changed();
};
