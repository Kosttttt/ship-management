#pragma once

#include "modules/documents/domain/DocumentPage.h"
#include "modules/documents/domain/DocumentSpace.h"

#include <QString>

class DocumentAttachmentRepository;
class DocumentAttachmentSets;
class DocumentDraftSnapshots;
class DocumentHistoryReader;
class DocumentImageStore;
class DocumentPageRepository;
class DocumentPageStatus;
class DocumentRestorer;
class DocumentRevisionDialog;
class DocumentRevisionStore;
class QWidget;

// The screen's history, comparison and restore actions: what History…,
// Revisions… and Compare with published open, and what they do with the
// answer (document-history-spec.md §2, §3, §4.1, §5).
//
// Split out of DocumentsWidget the same way DocumentTreeActions came out of
// DocumentTreePanel: the screen knows what is selected, and this knows which
// dialog that opens and what to re-read afterwards. Neither decides a rule —
// which revisions exist is the reader's answer and whether a restore is
// allowed is the service's (CLAUDE.md §4 rule 3).
class DocumentHistoryActions
{
public:
    DocumentHistoryActions(DocumentPageRepository& pages, DocumentRevisionStore& revisions,
                           DocumentHistoryReader& history, DocumentRestorer& restorer,
                           DocumentImageStore&           images,
                           DocumentAttachmentRepository& attachments,
                           DocumentAttachmentSets& sets, DocumentPageStatus& status,
                           DocumentDraftSnapshots& snapshots, QWidget* dialogParent);

    // §2. True when a revision was restored into the draft, so the caller
    // re-reads the page and the tree.
    // **The word for this document's children**
    // (documents-editor-fixes-spec.md §3.2): "section" in a Manual, "page"
    // in a Collection. Set by DocumentsWidget whenever the selected document
    // changes, which is the one place that knows.
    void setDocumentKind(SpaceKind kind) { m_kind = kind; }

    bool showHistory(const DocumentPageState& state, const DocumentSpace& space,
                     const QString& pageTitle, bool editable);

    // §3, for a Manual space.
    void showRevisions(const DocumentSpace& space);

    // §4.1. Takes a page id rather than a state, because the Publish
    // revision… dialog offers this against each page it lists and has only
    // the id — and because the draft and the published revision are read
    // here either way.
    void compareDraftWithPublished(const QString& pageId);

    // The dialog Compare with published would open, or nullptr with the
    // reason there is nothing to compare.
    //
    // Built separately from being shown so that a test can read the legend
    // without a modal dialog in the way: "Compare did nothing" was half of
    // what the developer saw, and a test that cannot look at the dialog
    // cannot tell the difference between opening it and not
    // (documents-layout-spec.md §1.4).
    DocumentRevisionDialog* draftComparisonFor(const QString& pageId, QString* whyNot);

private:
    DocumentPageRepository& m_pages;
    DocumentRevisionStore&  m_revisions;
    DocumentHistoryReader&  m_history;
    DocumentRestorer&       m_restorer;
    DocumentImageStore&     m_images;

    // The files, so a comparison can say what changed about them (§1.2 of
    // document-attachments-search-spec.md).
    DocumentAttachmentRepository& m_attachments;
    DocumentAttachmentSets&       m_sets;

    // "Does this page have unpublished changes?", asked in the one place
    // that answers it (documents-layout-spec.md §1.3).
    DocumentPageStatus&           m_status;

    // §1: the earlier copies of the draft, so History knows whether it has
    // anything to show for a page that was never published.
    DocumentDraftSnapshots&       m_snapshots;

    // Where the dialogs appear: the screen, so they are centred on the
    // window the user is looking at.
    QWidget* m_parent = nullptr;

    // §3.2's word, for the messages that have no space to hand.
    SpaceKind m_kind = SpaceKind::Collection;
};
