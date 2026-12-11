#include "modules/documents/ui/DocumentFileWiring.h"

#include "modules/documents/ui/DocumentDetailPresenter.h"
#include "modules/documents/ui/DocumentFileActions.h"
#include "modules/documents/ui/DocumentFileView.h"

DocumentFileWiring::DocumentFileWiring(DocumentFileView* view, DocumentFileActions* actions,
                                       DocumentDetailPresenter* presenter, QObject* parent)
    : QObject(parent)
{
    // Open and Save as… act on the version the view is showing, so that
    // nobody opens a published file while reading about an uploaded one.
    connect(view, &DocumentFileView::openRequested, this,
            [view, actions] { actions->open(view->shownVersionId()); });
    connect(view, &DocumentFileView::saveAsRequested, this,
            [view, actions] { actions->saveAs(view->shownVersionId()); });

    // Both change what is current, so the tree's marker and the view are
    // re-read together.
    connect(view, &DocumentFileView::uploadRequested, this, [this, actions, presenter] {
        if (actions->upload(presenter->document().id)) {
            emit changed();
        }
    });
    connect(view, &DocumentFileView::publishRequested, this, [this, actions, presenter] {
        if (actions->publish(presenter->document().id, presenter->document().name)) {
            emit changed();
        }
    });

    connect(view, &DocumentFileView::historyRequested, this, [actions, presenter] {
        actions->showHistory(presenter->document().id, presenter->document().name);
    });
}
