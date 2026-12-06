#include "modules/documents/ui/DocumentAttachmentWiring.h"

#include "modules/documents/ui/DocumentAttachmentActions.h"
#include "modules/documents/ui/DocumentAttachmentPanel.h"
#include "modules/documents/ui/DocumentDetailPresenter.h"

DocumentAttachmentWiring::DocumentAttachmentWiring(DocumentAttachmentPanel*   panel,
                                                   DocumentAttachmentActions* actions,
                                                   DocumentDetailPresenter*   presenter,
                                                   QObject*                   parent)
    : QObject(parent)
{
    // Each action answers true when something changed, so the list **and**
    // the page are re-read in one place (§1.2).
    const auto afterChange = [this](bool changed) {
        if (changed) {
            emit this->changed();
        }
    };

    connect(panel, &DocumentAttachmentPanel::addRequested, this,
            [actions, presenter, afterChange] {
                afterChange(actions->add(presenter->pageId()));
            });
    connect(panel, &DocumentAttachmentPanel::uploadRequested, this,
            [actions, afterChange](const QString& id) {
                afterChange(actions->uploadVersion(id));
            });
    connect(panel, &DocumentAttachmentPanel::removeRequested, this,
            [actions, afterChange](const QString& id) {
                afterChange(actions->removeOrUndo(id));
            });
    connect(panel, &DocumentAttachmentPanel::openRequested, this,
            [actions](const QString& id) { actions->open(id); });
    connect(panel, &DocumentAttachmentPanel::saveAsRequested, this,
            [actions](const QString& id) { actions->saveAs(id); });
    connect(panel, &DocumentAttachmentPanel::versionsRequested, this,
            [actions](const QString& id) { actions->showVersions(id); });
}
