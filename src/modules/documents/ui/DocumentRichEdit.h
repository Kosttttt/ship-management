#pragma once

#include <QStringList>

#include <memory>
#include <QTextEdit>

class QContextMenuEvent;
class QMenu;
class QMouseEvent;
class QPaintEvent;

class DocumentHeadingNumbers;
class DocumentImagePaste;
class DocumentImageStore;
class DocumentPictureActions;
class DocumentPictureTools;

// The page editor: a QTextEdit that knows about this module's pictures and
// about paste from Word (document-management-spec.md §6.1).
//
// Two jobs beyond what QTextEdit already does.
//
// **Pictures live in the database** (§4.2), so content refers to one by
// `doc-image:<id>` and this is what turns that into something to draw —
// through QTextDocument::loadResource(), which is the hook Qt provides for
// exactly this. Without it a page's pictures would be broken images.
//
// **Paste from Word** is cleaned on the way in by WordPasteCleaner: the
// structure survives and Word's fonts, sizes and colours do not. A paste
// that carries an image rather than HTML is stored and referred to the same
// way, so a screenshot pasted straight from the clipboard behaves like one
// inserted from a file.
class DocumentRichEdit : public QTextEdit
{
    Q_OBJECT

public:
    // The scheme content uses to refer to a stored picture. Public because
    // the editor writes it and the tests read it.
    static const char* imageScheme();

    // `images` is where pictures are stored and loaded. A reference, because
    // the module owns it for longer than any screen.
    DocumentRichEdit(DocumentImageStore& images, QWidget* parent = nullptr);

    // Out of line: the paste helper is only forward-declared above.
    ~DocumentRichEdit() override;

    // Stores the picture and puts a reference to it at the cursor.
    bool insertStoredImage(const QImage& image, QString* error);

    // **Pictures** (documents-editor-redesign-spec.md §6): selecting,
    // resizing and moving one is mouse work, so the editor owns it — it is
    // the widget the mouse arrives at. Exposed so a test can select a
    // picture and read back what a drag or a menu item did.
    DocumentPictureTools*   pictures() const { return m_pictures; }
    DocumentPictureActions* pictureActions() const { return m_pictureActions; }

    // **The two halves of a right-click**, separated so a test can drive
    // them (documents-editor-fixes-spec.md §2.5): the menu that was offered
    // and the picture it was offered about have to agree, and when they did
    // not the items sat there enabled and did nothing.
    //
    // selectPictureForMenu selects the picture the click is about and says
    // whether it found one; buildContextMenu returns the menu that follows,
    // which the caller owns.
    bool   selectPictureForMenu(QContextMenuEvent* event);
    QMenu* buildContextMenu(QContextMenuEvent* event);

    // §3.1: the page's own number, which the heading numbers beside the
    // text continue from. Empty leaves them off, which is what a
    // Collection page wants.
    void setPageNumber(const QString& number);

    // The numbers drawn beside this page's headings, for a test.
    QStringList headingNumbers() const;

    // The computed number of the heading the cursor is in, for §2's Copy
    // reference. Empty when there is none above the cursor.
    QString headingNumberAtCursor() const;

    // How much room the strip has, for the test that it is enough.
    int headingNumbersWidth() const;

    // Room on the left for the strip that draws them. Called by the
    // strip itself, which is the only thing that knows how wide it is.
    void reserveLeftMargin(int pixels);

signals:
    // **The right-click menu is being built**
    // (documents-editor-redesign-spec.md §3, §5, §6): the editor owns the
    // menu, and the things that can be done to a table, a box or a picture
    // belong to the classes that know about those. Each adds its own items.
    void contextMenuBuilding(QMenu* menu);

protected:
    // Where paste is cleaned (§6.1).
    void insertFromMimeData(const QMimeData* source) override;

    // §3: "Tab / Shift+Tab in a list". A QTextEdit otherwise inserts a tab
    // character, which in a numbered list is never what anybody meant.
    void keyPressEvent(QKeyEvent* event) override;

    // Where the table, box and picture items are added (§3, §5, §6).
    void contextMenuEvent(QContextMenuEvent* event) override;

    // §6: a click selects a picture, a corner handle resizes it and the
    // picture itself drags to a new place. Anything that is not about a
    // picture goes on to QTextEdit unchanged.
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

    // Draws §6's frame and handles over the finished page.
    void paintEvent(QPaintEvent* event) override;

private:
    // Pulls `data:` pictures out of pasted HTML into the image store and
    // rewrites the HTML to refer to them, so a paste from a web page or a
    // modern Word keeps its pictures instead of leaving dead references.


    DocumentImageStore&     m_images;
    DocumentPictureTools*   m_pictures       = nullptr;
    DocumentPictureActions* m_pictureActions = nullptr;
    std::unique_ptr<DocumentImagePaste> m_imagePaste;
    DocumentHeadingNumbers* m_headingNumbers = nullptr;

    // Whether this page has ever held text (documents-editor-fixes-spec.md
    // §2.6). "Cleared" means it had something and now has nothing; a page
    // that was always empty is one about to be written, and the style chosen
    // for its first line must stand.
    bool m_hasHadText = false;
};
