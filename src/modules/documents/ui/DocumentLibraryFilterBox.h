#pragma once

#include <QLineEdit>

class QKeyEvent;

// **The filter box above the library tree**
// (documents-editor-redesign-spec.md §8): type and the tree narrows to the
// folders, documents and sections whose number or title contains the text.
//
// A line edit of its own, for two reasons. Esc clears it — a QLineEdit does
// not do that by itself, and a filter you cannot get out of with the key
// everybody tries is worse than none. And it carries its own placeholder and
// clear button, so the one thing the panel has to do is put it above the
// tree.
//
// Not the search box: §8 keeps full-text search in the window's top bar.
// This narrows what is already on screen and never goes to the database —
// which is why it answers while you type and search does not.
class DocumentLibraryFilterBox : public QLineEdit
{
    Q_OBJECT

public:
    explicit DocumentLibraryFilterBox(QWidget* parent = nullptr);

protected:
    // §8: "Esc clears it." Handled here rather than with a shortcut, so it
    // works only while the box has the focus — Esc elsewhere on the screen
    // is not this box's business.
    void keyPressEvent(QKeyEvent* event) override;
};
