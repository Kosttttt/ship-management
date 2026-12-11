#pragma once

#include "modules/documents/domain/DocumentSpace.h"

#include <QString>

class DocumentPageRepository;
class LookupItemRepository;
class DocumentPublisher;
class DocumentRevisionStore;
class QWidget;

// Saving, discarding and publishing the page on the right of the Documents
// screen (document-management-spec.md §5, §6.2).
//
// The fourth of this module's small action classes, beside
// DocumentTreeActions, DocumentHistoryActions and
// DocumentAttachmentActions — and here for the same two reasons: the screen
// had grown past the size guideline (CLAUDE.md §9), and what a button asks
// before it writes is a different job from arranging the panels.
//
// Each function **returns true when something changed**, so the screen
// reloads in one place.
class DocumentPageActions
{
public:
    // `lookups` is the core editable lists — the change types §3.2 of
    // document-control-register-spec.md made a required field of the publish
    // dialog.
    DocumentPageActions(DocumentPageRepository& pages, DocumentRevisionStore& revisions,
                        DocumentPublisher& publisher, LookupItemRepository& lookups,
                        QWidget* dialogParent);

    // **The word for this document's children**
    // (documents-editor-fixes-spec.md §3.2): "section" in a Manual, "page"
    // in a Collection. Set by DocumentsWidget whenever the selected document
    // changes, which is the one place that knows.
    void setDocumentKind(SpaceKind kind) { m_kind = kind; }

    bool saveDraft(const QString& pageId, const QString& title, const QString& content);

    // **Autosave's save** (documents-editor-redesign-spec.md §2): no dialog
    // when it fails. A failed autosave is shown in the page's own status line
    // in red and retried every ten seconds, and a message box on that cycle
    // would make the application unusable until the cause was fixed. The
    // reason comes back in `error` so the status line can name it.
    bool saveDraftQuietly(const QString& pageId, const QString& title, const QString& content,
                          QString* error);

    // Asks first: a discarded draft cannot be got back, which is not true of
    // anything else on this screen.
    bool discardDraft(const QString& pageId);

    // Publish… on a Collection page. A Manual space's pages are published
    // with their manual's revision and never on their own (§6.2), which the
    // publisher refuses.
    bool publishPage(const QString& pageId);

private:
    DocumentPageRepository& m_pages;
    DocumentRevisionStore&  m_revisions;
    DocumentPublisher&      m_publisher;
    LookupItemRepository&   m_lookups;
    QWidget*                m_parent = nullptr;
    SpaceKind               m_kind   = SpaceKind::Collection;
};
