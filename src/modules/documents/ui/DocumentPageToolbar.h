#pragma once

#include "modules/documents/domain/DocumentPage.h"
#include "modules/documents/domain/DocumentSpace.h"

#include <QString>
#include <QWidget>

class QAction;
class QPushButton;
class QToolButton;

// **The row of things you can do to a page**
// (documents-editor-redesign-spec.md §1 and §2).
//
//     [Save] [Preview] [Publish Rev 4] [⋯]
//
// **Edit and Cancel are gone** (§2). There is no edit mode any more: a page
// you may change opens in the editor and saves itself, so there is nothing
// for Edit to start and nothing for Cancel to throw away. What replaces them
// is Preview — the way to see what the crew will see — and the ⋯ menu, which
// holds Discard draft (the deliberate way back to the published words) along
// with History and Revisions.
//
// Save stays, as a small button and Ctrl+S, because the developer asked for
// it: autosave is a safety net, and a person who has just written a procedure
// wants to press something.
//
// It decides nothing beyond which of its own buttons apply. Every rule it
// follows is handed to it.
class DocumentPageToolbar : public QWidget
{
    Q_OBJECT

public:
    explicit DocumentPageToolbar(QWidget* parent = nullptr);

    // Nothing selected: nothing can be done.
    void showNothing();

    // A page. `publishLabel` is "Publish Rev 4" — §2 asks the button to show
    // the number it will create, and only the screen can work that out.
    void showFor(const DocumentPageState& state, const DocumentSpace& space,
                 const QString& publishLabel, bool editable);

    // §2: Preview is read-only, and the way out of it is "Back to editing" —
    // the same button, renamed, so there is one place to press.
    void setPreviewing(bool previewing);

signals:
    void saveRequested();
    void previewRequested();
    void backToEditingRequested();

    void publishRequested();
    void publishRevisionRequested();
    void revisionsRequested();
    void historyRequested();

    // §2's ⋯ → Discard draft…, which the view confirms.
    void discardDraftRequested();

    // Offered while the page has unpublished changes
    // (document-history-spec.md §4.1).
    void compareWithPublishedRequested();


private:
    QPushButton* makeButton(const QString& text, const QString& objectName);
    void         updateButtons();

    QPushButton* m_save        = nullptr;
    QPushButton* m_preview     = nullptr;
    QPushButton* m_publish     = nullptr;
    QToolButton* m_more        = nullptr;

    // The ⋯ menu's items, kept so their enabled state can follow the page.
    QAction* m_history      = nullptr;
    QAction* m_revisions    = nullptr;
    QAction* m_compare      = nullptr;
    QAction* m_discardDraft = nullptr;

    // What showFor() last decided, so setPreviewing() can put the row back
    // exactly as it was rather than guessing.
    bool m_previewing       = false;
    bool m_anyPage          = false;
    bool m_editable         = false;
    bool m_canPublishPage   = false;
    bool m_canPublishManual = false;
};
