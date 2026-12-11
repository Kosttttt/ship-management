#pragma once

#include <QObject>
#include <QString>

class DocumentDetailPresenter;
class DocumentHistoryActions;
class DocumentLibraryTree;
class DocumentPageActions;
class DocumentPageView;
class DocumentSpaceRepository;

// **What each button above a page does, and what autosave's write does**
// (documents-editor-redesign-spec.md §2 and §9.2).
//
// The third of these wiring classes, beside DocumentAttachmentWiring and
// DocumentFileWiring and for the same reason: DocumentsWidget had grown to
// 372 lines, past CLAUDE.md §9's ~300 (documents-editor-fixes-spec.md §4).
// The spec offered "a small DocumentsWiring helper given the pieces it
// connects"; three small ones along the screen's own three views is the
// cleaner seam, because each is then the whole answer to "what happens when
// I press this?" for one view, and the names already existed.
//
// **The save carries the page it belongs to.** Taking the id from the
// presenter at the moment of writing is exactly the bug the developer found:
// by the time a click on another section reaches this screen, the presenter
// has already selected that other section, so the first section's words
// would be written over the second one's. The page view says which page its
// words came from, and that id is what is written.
class DocumentPageWiring : public QObject
{
    Q_OBJECT

public:
    // Connects everything in its constructor; there is nothing to call
    // afterwards.
    DocumentPageWiring(DocumentPageView* view, DocumentPageActions* pageActions,
                       DocumentHistoryActions* historyActions,
                       DocumentDetailPresenter* presenter, DocumentLibraryTree* tree,
                       DocumentSpaceRepository& spaces, QObject* parent = nullptr);

signals:
    // Something was written, so the tree and the two right-hand columns are
    // stale.
    void changed();

private:
    void saveDraftFor(const QString& pageId, const QString& title, const QString& content);
    void showHistory();

    DocumentPageView*        m_view          = nullptr;
    DocumentPageActions*     m_pageActions   = nullptr;
    DocumentHistoryActions*  m_history       = nullptr;
    DocumentDetailPresenter* m_presenter     = nullptr;
    DocumentLibraryTree*     m_tree          = nullptr;
    DocumentSpaceRepository& m_spaces;
};
