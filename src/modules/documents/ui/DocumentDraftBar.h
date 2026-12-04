#pragma once

#include "modules/documents/domain/DocumentPage.h"
#include "modules/documents/domain/DocumentSpace.h"

#include <QFrame>

class QLabel;
class QPushButton;

// The **"This section has unpublished changes"** strip above a page
// (document-management-spec.md §5, document-history-spec.md §4.1), with
// Compare with published, Continue editing and Discard draft.
//
// Split from DocumentPageView for size when
// documents-discoverability-spec.md §6 added the Attachments toggle to that
// toolbar (CLAUDE.md §9). It is a self-contained strip: it is shown or not,
// it says one sentence, and it offers three buttons — none of which the page
// around it needs to know about.
//
// Its wording follows §4: a manual's children are **sections**, so the bar
// above one says section and not page.
class DocumentDraftBar : public QFrame
{
    Q_OBJECT

public:
    explicit DocumentDraftBar(QWidget* parent = nullptr);

    // Whether the strip belongs on screen, and what it should say.
    //
    // It is about an unpublished change to something **already published**:
    // on a page that has never been published there is nothing to compare
    // against, and the revision line already says "Draft — not published".
    void showFor(const DocumentPageState& state, const DocumentSpace& document, bool editable,
                 bool reading);

signals:
    void continueEditingRequested();
    void compareWithPublishedRequested();
    void discardDraftRequested();

private:
    QLabel*      m_label    = nullptr;
    QPushButton* m_continue = nullptr;
    QPushButton* m_compare  = nullptr;
    QPushButton* m_discard  = nullptr;
};
