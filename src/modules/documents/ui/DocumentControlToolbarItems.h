#pragma once

#include <QList>
#include <QString>

struct DocumentLibraryTargets;
class QAction;
class QMenu;

// **The ⋯ menu's document-control items**
// (document-control-register-spec.md §3.1, §3.5, §3.6, §4): Properties…,
// Record review…, Archive document…, Unarchive document, Show archived and
// Lists…
//
// A plain struct of actions with two functions over it, like
// DocumentLibraryTargets beside it — the toolbar still owns the menu and
// still emits the signals, so there is no extra widget and nothing new to
// connect through. It is here because DocumentLibraryToolbar.cpp reached 303
// lines when these six items were added to it, and this is the piece that
// came away whole (CLAUDE.md §9).
struct DocumentControlToolbarItems {
    QAction* properties   = nullptr;
    QAction* recordReview = nullptr;
    QAction* archive      = nullptr;
    QAction* unarchive    = nullptr;
    QAction* showArchived = nullptr;
    QAction* lists        = nullptr;

    // Adds them to the menu, in the order somebody works through them: what
    // the document is, that it was reviewed, that it is out of use — then the
    // two that are about the library rather than one document.
    void addTo(QMenu* menu);

    // What each item should be greyed to, for the selection the toolbar has
    // just been given. `readOnlyTooltip` is the one sentence the toolbar
    // greys every write with, passed in so this cannot word it differently.
    void update(const DocumentLibraryTargets& targets, bool libraryEditable,
                const QString& readOnlyTooltip);

    // For the tests and for the toolbar's own moreItems().
    QList<QAction*> all() const;
};
