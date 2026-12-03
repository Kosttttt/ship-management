#include "modules/documents/ui/DocumentDetailPresenter.h"

#include "modules/documents/data/DocumentPageRepository.h"
#include "modules/documents/data/DocumentSpaceRepository.h"
#include "modules/documents/service/DocumentFilePublisher.h"
#include "modules/documents/service/DocumentPageStatus.h"
#include "modules/documents/ui/DocumentAttachmentPanel.h"
#include "modules/documents/ui/DocumentDetailView.h"
#include "modules/documents/ui/DocumentLibraryTree.h"

#include <QCoreApplication>
#include <QMessageBox>

#include <optional>

namespace {

QString translated(const char* text)
{
    return QCoreApplication::translate("DocumentDetailPresenter", text);
}

} // namespace

DocumentDetailPresenter::DocumentDetailPresenter(
    DocumentSpaceRepository& spaces, DocumentPageRepository& pages, DocumentPageStatus& status,
    DocumentFilePublisher& filePublisher, DocumentLibraryTree* tree, DocumentDetailView* detail,
    DocumentAttachmentPanel* attachments, QWidget* dialogParent)
    : m_spaces(spaces)
    , m_pages(pages)
    , m_status(status)
    , m_filePublisher(filePublisher)
    , m_tree(tree)
    , m_detail(detail)
    , m_attachments(attachments)
    , m_parent(dialogParent)
{
}

void DocumentDetailPresenter::selected(const DocumentLibraryNode& node)
{
    m_document = m_tree->currentDocument();
    m_pageId   = node.isPage() ? node.id : QString();
    refresh();
}

void DocumentDetailPresenter::refresh()
{
    const DocumentLibraryNode node = m_tree->selectedNode();

    // §5: the right column is a page's attachments. A File document *is* the
    // file and a folder has none, so there is no column there rather than an
    // empty one.
    m_attachments->setVisible(node.isPage());

    if (node.isNone()) {
        m_detail->showNothing(translated("Choose a document on the left."));
        return;
    }
    if (node.isFolder()) {
        showFolder(node);
        return;
    }
    if (m_document.isFile()) {
        showFile();
        return;
    }
    showPage();
}

void DocumentDetailPresenter::showFolder(const DocumentLibraryNode& node)
{
    int folders   = 0;
    int documents = 0;
    m_tree->countInside(node.id, &folders, &documents);
    m_detail->showFolder(m_tree->trail(), folders, documents);
}

void DocumentDetailPresenter::showFile()
{
    DocumentFileState state;
    if (!m_filePublisher.stateOf(m_document.id, &state)) {
        QMessageBox::warning(m_parent, translated("Could not read the document"),
                             m_filePublisher.errorString());
        m_detail->showNothing(translated("This document could not be read."));
        return;
    }

    // §4: a vessel may read a company document and may not change it. The
    // repository is what refuses; this only greys the buttons.
    m_detail->showFile(m_document, state, m_tree->trail(), m_spaces.mayEdit(m_document));
}

void DocumentDetailPresenter::showPage()
{
    const bool editable = m_spaces.mayEdit(m_document);

    if (m_pageId.isEmpty()) {
        // The document is selected rather than one of its pages — which is
        // also how a brand new Manual starts, with no pages at all.
        m_detail->showNothing(translated("This document has no pages yet."));
        m_attachments->showFor(QString(), false);
        return;
    }

    DocumentPageState state;
    if (!currentState(&state)) {
        m_detail->showNothing(translated("This page is no longer there."));
        m_attachments->showFor(QString(), false);
        return;
    }

    m_detail->showPage(state, m_document, m_tree->trail(), editable);
    m_attachments->showFor(m_pageId, editable);
}

bool DocumentDetailPresenter::currentState(DocumentPageState* state)
{
    std::optional<DocumentPage> page;
    if (!m_pages.findById(m_pageId, &page) || !page.has_value()) {
        return false;
    }

    // Which revision is current, the manual's number for it, and whether
    // anything about the page is unpublished — all three asked of
    // DocumentPageStatus, so that a state handed to the page view can never
    // be missing the last one (documents-layout-spec.md §1.3).
    if (!m_status.stateFor(*page, m_document.isManual(), state)) {
        QMessageBox::warning(m_parent, translated("Could not read the page"),
                             m_status.errorString());
        return false;
    }
    return true;
}
