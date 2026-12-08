#pragma once

#include <QObject>
#include <QSizeF>

class QMenu;

class DocumentPictureTools;
class DocumentRichEdit;

// **What the right-click menu offers a picture**
// (documents-editor-redesign-spec.md §6): Size (25 / 50 / 75 / 100 % of the
// page width, or Original size), Align (left / centre / right), Replace
// picture… and Delete.
//
// The other half of `DocumentPictureTools`, which does the mouse work —
// selecting, the frame and its handles, resizing and moving. The two were
// split when the one class passed the 300-line guideline (CLAUDE.md §9): the
// seam is between pointing at a picture and commanding one, and only this
// half opens dialogs.
//
// Every command works on whatever picture the tools have selected, so there
// is one answer to "which picture is this about" and the menu cannot act on
// a different one from the frame the user can see.
class DocumentPictureActions : public QObject
{
    Q_OBJECT

public:
    DocumentPictureActions(DocumentPictureTools& tools, DocumentRichEdit* editor);

    // Adds §6's items, and only when a picture is selected: the menu over
    // ordinary text says nothing about pictures.
    void addItemsTo(QMenu* menu);

    // §6: "25 % / 50 % / 75 % / 100 % of the page width, or Original size".
    void setWidthPercent(int percent);
    void setOriginalSize();

    // §6: "left / centre / right (a picture sits on its own line)".
    void setAlignment(Qt::Alignment alignment);

    void replacePicture();
    void deletePicture();

private:
    DocumentPictureTools& m_tools;
    DocumentRichEdit*     m_editor = nullptr;
};
