#pragma once

#include "modules/documents/domain/DocumentPage.h"
#include "modules/documents/domain/DocumentSpace.h"

#include <QString>
#include <QWidget>

class QLabel;
class QLineEdit;
class QToolButton;

// **The top of a page**: the controlled-document line, the title you type
// straight into, and what autosave has to say about it
// (documents-editor-redesign-spec.md §7 and §2).
//
//     SMS-DM-02 · Deck Manual · Rev 3 in force
//     [2 Mooring                    ]  Draft · saved 10:42
//
// Three things that used to be in three places. The header line is new (§7);
// the title was a plain box at the top of the editor, reachable only after
// pressing Edit; the status did not exist, because nothing saved by itself.
// They belong together because they are all *about this page* rather than
// *things to do to it* — the doing is DocumentPageToolbar's row.
//
// **The number is drawn, never typed** (§4): the title box holds "Mooring"
// and the number in front of it is computed from the page's position. That is
// why the number is a label of its own rather than part of the text: a box
// holding "2 Mooring" would be edited into "2 Mooring" being the title, and
// `CLAUDE.md` §6.7 wants no derived value stored.
//
// It decides nothing. Everything it shows is handed to it.
class DocumentPageHeader : public QWidget
{
    Q_OBJECT

public:
    explicit DocumentPageHeader(QWidget* parent = nullptr);

    // Nothing selected: the message where the title would be, nothing else.
    void showNothing(const QString& message);

    // One page. `revisionLine` is the already-composed revision phrase
    // (document-control-register-spec.md §3.2); `numberPrefix` is §4's
    // computed section number, empty for a Collection page.
    void showFor(const DocumentPageState& state, const DocumentSpace& space,
                 const QString& revisionLine, const QString& numberPrefix, bool editable);

    // §2's status sentence, composed by DocumentAutosave. Shown in red when
    // a save failed, because that is the one case the reader must not miss.
    void setStatus(const QString& text, bool failed);

    // What is in the title box, trimmed.
    QString title() const;

    // §5 of the follow-ups round, kept: a brand-new section opens with its
    // title selected, ready to be typed over.
    void selectTitle();

    // The header line, for a test to read without a window.
    QString headerLine() const;
    QString statusText() const;

    // §3 of documents-polish-before-import-spec.md: the Reading mode
    // button shows which state the screen is in, so there is always
    // something on screen to turn it off with — the mistake §1 of the
    // discoverability round was about (a fold with no way back).
    void setReadingMode(bool on);

signals:
    // §3: the button was pressed.
    void readingModeToggled();

    // The title box was typed in. Autosave treats this exactly like a change
    // in the body: a renamed section is a changed draft.
    void titleEdited();

private:
    QLabel*    m_headerLine = nullptr;
    QLabel*    m_number     = nullptr;
    QLineEdit* m_title      = nullptr;
    QLabel*    m_status     = nullptr;

    // §3: Reading mode, beside the status. In the header rather than in
    // the toolbar because the toolbar is one of the things reading mode
    // hides, and a button that hides itself is no way back.
    QToolButton* m_reading = nullptr;
};
