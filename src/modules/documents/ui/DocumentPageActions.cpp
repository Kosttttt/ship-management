#include "modules/documents/ui/DocumentPageActions.h"

#include "modules/documents/data/DocumentPageRepository.h"
#include "modules/documents/data/DocumentRevisionStore.h"
#include "modules/documents/service/DocumentPublisher.h"
#include "modules/documents/ui/DocumentPublishDialog.h"

#include <QCoreApplication>
#include <QMessageBox>

#include <optional>

namespace {

QString translated(const char* text)
{
    return QCoreApplication::translate("DocumentPageActions", text);
}

} // namespace

DocumentPageActions::DocumentPageActions(DocumentPageRepository& pages,
                                         DocumentRevisionStore&  revisions,
                                         DocumentPublisher& publisher, QWidget* dialogParent)
    : m_pages(pages)
    , m_revisions(revisions)
    , m_publisher(publisher)
    , m_parent(dialogParent)
{
}

bool DocumentPageActions::saveDraft(const QString& pageId, const QString& title,
                                    const QString& content)
{
    if (pageId.isEmpty()) {
        return false;
    }
    if (!m_pages.saveDraft(pageId, title, content)) {
        QMessageBox::warning(m_parent, translated("Could not save the page"),
                             m_pages.errorString());
        return false;
    }
    return true;
}

bool DocumentPageActions::discardDraft(const QString& pageId)
{
    if (pageId.isEmpty()) {
        return false;
    }

    QMessageBox confirm(m_parent);
    confirm.setIcon(QMessageBox::Question);
    confirm.setWindowTitle(translated("Discard draft?"));
    confirm.setText(translated("Throw away the unpublished changes to this page?"));
    confirm.setInformativeText(
        translated("The page goes back to its published version. This cannot be undone."));
    confirm.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    confirm.setDefaultButton(QMessageBox::No);

    if (confirm.exec() != QMessageBox::Yes) {
        return false;
    }

    if (!m_pages.clearDraft(pageId)) {
        QMessageBox::warning(m_parent, translated("Could not discard the draft"),
                             m_pages.errorString());
        return false;
    }
    return true;
}

bool DocumentPageActions::publishPage(const QString& pageId)
{
    if (pageId.isEmpty()) {
        return false;
    }

    std::optional<DocumentPage> page;
    if (!m_pages.findById(pageId, &page) || !page.has_value()) {
        return false;
    }

    int next = 0;
    m_revisions.nextPageNumber(pageId, &next);

    DocumentPublishDialog* dialog =
        DocumentPublishDialog::forPage(page->draftTitle, next, m_parent);
    const int     answer = dialog->exec();
    const QString note   = dialog->note();
    dialog->deleteLater();

    if (answer != QDialog::Accepted) {
        return false;
    }

    if (!m_publisher.publishPage(pageId, note)) {
        QMessageBox::warning(m_parent, translated("Could not publish the page"),
                             m_publisher.errorString());
        return false;
    }
    return true;
}
