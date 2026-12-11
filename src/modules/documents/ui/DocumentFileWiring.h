#pragma once

#include <QObject>

class DocumentDetailPresenter;
class DocumentFileActions;
class DocumentFileView;

// **What each button of a File document's view does**
// (document-library-spec.md §6).
//
// The second of these wiring classes, beside DocumentAttachmentWiring and
// for the same reason: DocumentsWidget had grown past CLAUDE.md §9's size
// (documents-editor-fixes-spec.md §4), and connecting one view's buttons to
// one action class is a job of its own — it is given the three pieces it
// joins rather than reaching into the screen for them, so nothing here
// knows that there is a tree, a register or an attachments panel.
//
// Open and Save as… act on **the version the view is showing**, so that
// nobody opens a published file while reading about an uploaded one; Upload
// and Publish act on the selected document, which the presenter holds.
class DocumentFileWiring : public QObject
{
    Q_OBJECT

public:
    // Connects everything in its constructor; there is nothing to call
    // afterwards.
    DocumentFileWiring(DocumentFileView* view, DocumentFileActions* actions,
                       DocumentDetailPresenter* presenter, QObject* parent = nullptr);

signals:
    // Something was written, so the tree and the two right-hand columns are
    // stale.
    void changed();
};
