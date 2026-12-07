#pragma once

#include "modules/documents/domain/DocumentPage.h"
#include "modules/documents/domain/DocumentSpace.h"

#include <QString>
#include <QWidget>

class QLabel;
class QPushButton;

// **The row above a page**: its revision line on the left, and the actions on
// the right (documents-layout-spec.md §2.3, documents-discoverability-spec.md
// §6, step4-followups-spec.md §4).
//
//     Rev 3 · Content · effective 15 Mar 2027   [History][Edit][Publish…][Attachments (2)]
//     Rev 3 · Content · effective 15 Mar 2027                  [Save][Cancel][Attachments (2)]
//
// Split out of DocumentPageView, which went over CLAUDE.md §9's ~300 lines
// when §4 added Save and Cancel to it — the same seam, and the same reason,
// as DocumentPageEditor before it. The view shows a page; this row says what
// can be done to it.
//
// It decides nothing beyond which of its own buttons apply. Every rule it
// follows is handed to it: whether the library may be written to, whether the
// page has ever been published, whether the document is a Manual. The one
// thing it owns is §4's rule that **reading and editing have different
// buttons in the same place** — because that rule is about this row.
class DocumentPageToolbar : public QWidget
{
    Q_OBJECT

public:
    explicit DocumentPageToolbar(QWidget* parent = nullptr);

    // Nothing selected: the line is cleared and nothing can be done.
    void showNothing();

    // A page being read. `revisionLine` is §3.2's line, already composed by
    // DocumentRevisionLines — the same text the overview and the file view
    // show.
    void showFor(const DocumentPageState& state, const DocumentSpace& space,
                 const QString& revisionLine, bool editable);

    // §4: swaps the reading buttons for Save and Cancel, in the same place.
    void setEditing(bool editing);

    // §6: what the Attachments toggle should read and show — the column's own
    // answer, pushed in rather than guessed here.
    void setAttachmentsState(bool shown, int count);

signals:
    void editRequested();
    void saveRequested();
    void cancelRequested();

    void historyRequested();
    void publishRequested();
    void publishRevisionRequested();
    void revisionsRequested();

    void attachmentsToggleRequested(bool shown);

private:
    QPushButton* makeButton(const QString& text, const QString& objectName);

    // One function for both modes, because every button here is "visible in
    // exactly one of the two" and two functions would be two places to forget
    // one in.
    void updateButtons();

    QLabel* m_revision = nullptr;

    QPushButton* m_edit            = nullptr;
    QPushButton* m_save            = nullptr;
    QPushButton* m_cancel          = nullptr;
    QPushButton* m_history         = nullptr;
    QPushButton* m_publish         = nullptr;
    QPushButton* m_publishRevision = nullptr;
    QPushButton* m_revisions       = nullptr;
    QPushButton* m_attachments     = nullptr;

    // What showFor() last decided for the reading buttons, so setEditing()
    // can put them back exactly as they were rather than guessing.
    bool m_editing        = false;
    bool m_canPublishPage = false;
    bool m_canPublishManual = false;
    bool m_hasRevisions   = false;
    bool m_anyPage        = false;
};
