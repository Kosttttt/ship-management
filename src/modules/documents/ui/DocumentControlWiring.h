#pragma once

#include <QObject>
#include <QString>

#include <memory>

class DocumentAppliesTo;
class DocumentControlActions;
class DocumentControlWrites;
class DocumentDetailView;
class DocumentLibrarySelector;
class DocumentLibraryToolbar;
class DocumentLibraryTree;
class DocumentRegisterActions;
class DocumentRegisterReader;
class DocumentSpaceRepository;
class LookupItemRepository;
class VesselRepository;
class QWidget;

// **The document control register, joined to the screen**
// (document-control-register-spec.md §3.1, §3.5, §3.6, §3.7, §4).
//
// One class for the whole of this step's wiring, because every piece of it
// answers the same two questions: which document is selected, and which
// library is being looked at. Properties…, Record review…, Archive,
// Unarchive, Lists…, Show archived and the Register button would otherwise
// be seven more connections inside DocumentsWidget, which CLAUDE.md §9 has
// already cost this project once.
//
// It owns the two action objects and nothing on screen: the toolbar, the
// tree and the middle column are the screen's, and are passed in.
class DocumentControlWiring : public QObject
{
    Q_OBJECT

public:
    DocumentControlWiring(DocumentSpaceRepository& documents, DocumentControlWrites& writes,
                          DocumentAppliesTo& appliesTo, DocumentRegisterReader& reader,
                          LookupItemRepository& lookups, VesselRepository& vessels,
                          bool isOffice, DocumentLibraryToolbar* toolbar,
                          DocumentLibrarySelector* selector, DocumentLibraryTree* tree,
                          DocumentDetailView* detail, QWidget* dialogParent);

    // Out of line: the two action objects are types this header only names.
    ~DocumentControlWiring() override;

    // §3.7: whether the register is what the middle column is showing. The
    // screen asks before it redraws that column, so a selection change does
    // not throw the register away under somebody's hands.
    bool registerShown() const { return m_registerShown; }

    // Re-reads the register, if it is showing. Called after anything that
    // writes.
    void refreshRegister();

    // §3.5: the remembered "Show archived", applied to the tree at startup.
    void applyRememberedShowArchived();

    // **Opens the register, narrowed to the reviews that are due**
    // (step4-followups-spec.md §6): what the attention line's View button
    // asks for on a document row. The button on the toolbar is pressed in
    // too, so the screen does not show the register with the button up.
    void showReviewsDue();

    // Puts the Register button back up without asking the screen to redraw:
    // for the callers that are about to redraw anyway, which is every
    // selection in the tree.
    void closeRegister();

signals:
    // Something was written, so the tree and the middle column are stale.
    void changed();

private:
    void setRegisterShown(bool shown);

    // The document the control actions act on: whatever the tree has
    // selected, asked once so Properties… and Archive cannot be given
    // different answers.
    QString selectedDocumentId() const;

    std::unique_ptr<DocumentControlActions>  m_actions;
    std::unique_ptr<DocumentRegisterActions> m_register;

    DocumentLibraryToolbar*  m_toolbar  = nullptr;
    DocumentLibrarySelector* m_selector = nullptr;
    DocumentLibraryTree*     m_tree     = nullptr;
    DocumentDetailView*      m_detail   = nullptr;

    bool m_registerShown = false;
};
