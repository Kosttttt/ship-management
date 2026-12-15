#pragma once

#include <QObject>

class DocumentDetailView;
class DocumentLibraryPanel;
class DocumentSideColumn;
class QAction;
class QWidget;

// **Reading mode** (documents-polish-before-import-spec.md §3).
//
// Reading a procedure is the most common thing anybody does in this module,
// and until now it had no affordance of its own: the panels folded one at a
// time, and the procedure itself got the narrowest column on the screen,
// between a tree and a side panel. One toggle gives it the window.
//
// On: the library tree, the side panels and the toolbars go, and the text is
// centred in a column about 80 characters wide, set a little larger. The
// header line — number, title, revision — stays, because a reader who cannot
// see which revision they are reading is the one thing worse than a narrow
// column.
//
// Off: everything comes back **exactly** as it was, each side panel included.
// Hiding the whole column rather than folding its parts is what makes that
// true for nothing: a widget that was hidden and shown again has forgotten
// nothing in between.
//
// A class of its own rather than more of DocumentsWidget, which is where
// DocumentColumnLayout already went for the same reason (CLAUDE.md §9): the
// screen owns what its buttons do to documents, and where the columns are
// belongs out here.
class DocumentReadingMode : public QObject
{
    Q_OBJECT

public:
    // The widgets are the screen's; this only hides and shows them.
    DocumentReadingMode(DocumentLibraryPanel* library, DocumentSideColumn* side,
                        DocumentDetailView* detail, QWidget* screen);

    bool isOn() const { return m_on; }

    // Restores what was remembered from last time. Called once, after the
    // screen is built — not from the constructor, which runs before the
    // widgets are laid out.
    void restoreRemembered();

public slots:
    // §3: F11 and the header's button both reach this; Esc only ever leaves.
    void toggle();
    void setOn(bool on);
    void leave();

signals:
    // So the header's button can show which state it is in.
    void changed(bool on);

private:
    void apply();

    DocumentLibraryPanel* m_library = nullptr;
    DocumentSideColumn*   m_side    = nullptr;
    DocumentDetailView*   m_detail  = nullptr;
    QWidget*              m_screen  = nullptr;

    bool m_on = false;
};
