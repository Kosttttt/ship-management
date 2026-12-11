#include "modules/documents/ui/DocumentDetailPresenter.h"

#include "core/LookupItemRepository.h"

#include "modules/documents/data/DocumentPageRepository.h"
#include "modules/documents/data/DocumentRevisionStore.h"
#include "modules/documents/data/DocumentSpaceRepository.h"
#include "modules/documents/domain/DocumentNumbering.h"
#include "modules/documents/domain/DocumentWords.h"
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
    DocumentFilePublisher& filePublisher, DocumentRevisionStore& revisions,
    LookupItemRepository& lookups, DocumentRegisterReader& registerReader,
    DocumentLibraryTree* tree, DocumentDetailView* detail,
    DocumentAttachmentPanel* attachments, QWidget* dialogParent)
    : m_spaces(spaces)
    , m_pages(pages)
    , m_status(status)
    , m_filePublisher(filePublisher)
    , m_revisions(revisions)
    , m_revisionLines(revisions, lookups)
    , m_register(registerReader)
    , m_tree(tree)
    , m_detail(detail)
    , m_attachments(attachments)
    , m_parent(dialogParent)
{
}

void DocumentDetailPresenter::selected(const DocumentLibraryNode& node)
{
    m_document = m_tree->currentDocument();
    if (m_onDocumentChanged) {
        m_onDocumentChanged(m_document.kind);
    }
    m_pageId   = node.isPage() ? node.id : QString();
    refresh();
}

void DocumentDetailPresenter::updateAttachments(const DocumentLibraryNode& node)
{
    if (node.isPage()) {
        return; // showPage() hands it the page and the permission
    }

    // §6: "hidden only for File documents and folders, and then the strip
    // says why". The column stays, as a strip, so there is always something
    // to click to bring it back.
    if (node.isFolder()) {
        m_attachments->showUnavailable(translated("A folder holds documents, not files."));
        return;
    }
    if (m_document.isFile()) {
        m_attachments->showUnavailable(translated("A File document is the file itself."));
        return;
    }
    if (node.isDocument()) {
        m_attachments->showUnavailable(
            translated("Attachments belong to a %1 of this document.")
                .arg(DocumentWords::child(m_document.kind)));
        return;
    }
    m_attachments->showUnavailable(translated("Choose a %1 to see its attachments.")
                                    .arg(DocumentWords::child(m_document.kind)));
}

void DocumentDetailPresenter::refresh()
{
    const DocumentLibraryNode node = m_tree->selectedNode();
    updateAttachments(node);

    if (node.isNone()) {
        // §5: an empty library is a state of its own, with the two buttons
        // that get somebody out of it — not the same thing as "choose
        // something", which is what a library with contents says.
        const bool empty = m_tree->contents().folders.isEmpty()
                           && m_tree->contents().documents.isEmpty();
        if (empty) {
            m_detail->showEmptyLibrary(m_tree->libraryEditable());
        } else {
            m_detail->showNothing(translated("Choose a document on the left."));
        }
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
    if (node.isDocument()) {
        showDocument();
        return;
    }
    showPage();
}

QList<DocumentOverviewEntry>
DocumentDetailPresenter::entriesInFolder(const QString& folderId) const
{
    QList<DocumentOverviewEntry> entries;

    // Folders first, then documents — the order the tree uses, so the list
    // in the middle reads the same way as the tree on the left.
    for (const DocumentFolder& folder : m_tree->contents().folders) {
        if (folder.parentId != folderId) {
            continue;
        }
        DocumentOverviewEntry entry;
        entry.id       = folder.id;
        entry.name     = folder.name;
        entry.isFolder = true;
        entries.append(entry);
    }
    for (const DocumentSpace& document : m_tree->contents().documents) {
        if (document.folderId != folderId) {
            continue;
        }
        DocumentOverviewEntry entry;
        entry.id       = document.id;
        entry.name     = document.name;
        entry.kind     = document.kind;
        entry.revision = m_tree->documentRevision(document.id);
        entries.append(entry);
    }
    return entries;
}

QList<DocumentOverviewEntry>
DocumentDetailPresenter::sectionsOf(const QString& documentId) const
{
    QList<DocumentOverviewEntry> entries;

    // The pages the tree has loaded, which are this document's whenever it
    // is the one selected — so the table of contents costs no query.
    if (m_tree->contents().currentDocumentId != documentId) {
        return entries;
    }
    for (const DocumentPage& page : m_tree->contents().pages) {
        DocumentOverviewEntry entry;
        entry.id   = page.id;
        entry.name = m_tree->pageTitle(page.id);
        entries.append(entry);
    }
    return entries;
}

void DocumentDetailPresenter::showFolder(const DocumentLibraryNode& node)
{
    m_detail->showFolder(m_tree->trail(), entriesInFolder(node.id),
                         m_tree->libraryEditable());
}

void DocumentDetailPresenter::showDocument()
{
    // §1's bug was here: selecting a document showed "This document has no
    // pages yet" whether or not it had any, because the only thing the
    // middle column could show was one page. It shows the document now, and
    // the "none yet" message belongs to the contents list, which can count.
    // document-control-register-spec.md §3.2: the same revision line the page
    // header and the file view show, composed in one place.
    // §3.6: the next-review date and its colour, taken from the same row the
    // register shows, so the two cannot disagree.
    QString       reviewLine;
    ReviewUrgency urgency = ReviewUrgency::None;
    std::optional<DocumentRegisterReader::Row> row;
    if (m_register.rowFor(m_document.id, QDate::currentDate(), &row) && row.has_value()) {
        reviewLine = nextReviewPhrase(row->nextReviewDue, QDate::currentDate());
        urgency    = row->reviewUrgency;
    }

    m_detail->showDocument(m_tree->trail(), m_document,
                           m_revisionLines.forDocument(m_document.id), reviewLine, urgency,
                           sectionsOf(m_document.id), m_spaces.mayEdit(m_document));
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
    m_detail->showFile(m_document, state, m_revisionLines.forDocument(m_document.id),
                       m_tree->trail(), m_spaces.mayEdit(m_document));
}

void DocumentDetailPresenter::showPage()
{
    const bool editable = m_spaces.mayEdit(m_document);

    DocumentPageState state;
    if (!currentState(&state)) {
        m_detail->showNothing(
            translated("This %1 is no longer there.").arg(DocumentWords::child(m_document.kind)));
        m_attachments->showUnavailable(
            translated("Choose a %1 to see its attachments.")
                .arg(DocumentWords::child(m_document.kind)));
        return;
    }

    // §4: the section's computed number, for the header to draw in front of
    // the title. The pages the tree has loaded are this document's whenever
    // it is the one selected, so this costs no query.
    const QString numberPrefix =
        DocumentNumbering::forPage(m_tree->contents().pages, m_document.kind, m_pageId);

    m_detail->showPage(state, m_document, m_revisionLines.forPage(state), m_tree->trail(),
                       editable, numberPrefix, publishLabelFor(state));
    m_attachments->showFor(m_pageId, editable);
}

// documents-editor-redesign-spec.md §2: "Publish Rev N ... shows the number
// it will create." Which number that is depends on what is being published:
// a page of a Manual is published with the manual's next revision, a
// Collection page with its own next number (§6.2 of the management spec).
QString DocumentDetailPresenter::publishLabelFor(const DocumentPageState& state)
{
    int number = 0;
    if (m_document.isManual()) {
        if (!m_revisions.nextSpaceNumber(m_document.id, &number)) {
            return QString();
        }
    } else if (!m_revisions.nextPageNumber(state.page.id, &number)) {
        return QString();
    }
    return translated("Publish Rev %1").arg(number);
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
        QMessageBox::warning(m_parent, translated("Could not read the %1").arg(DocumentWords::child(m_document.kind)),
                             m_status.errorString());
        return false;
    }
    return true;
}
