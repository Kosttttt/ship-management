#pragma once

#include <QString>

class DocumentImageStore;
class QImage;

// **Getting a picture into the document** — one inserted from a file, one
// copied from another program, and the base64 pictures a pasted web page or
// a Word document brings with it (documents-editor-redesign-spec.md §6,
// §6.1).
//
// Split out of DocumentRichEdit, which had reached 363 lines
// (documents-editor-fixes-spec.md §4; CLAUDE.md §9's ~300). The seam divides
// what the editor *is* from what arrives in it: the rest of that class is
// mouse events, key events and painting, and this is the one piece that
// talks to the image store and understands what a clipboard HTML fragment
// holds. Everything here can be tested without a window.
//
// **Why pictures are pulled into the database before the paste is cleaned:**
// the cleaner then sees a short `document-image:<id>` reference it can keep
// rather than megabytes of base64 it would have to carry around.
class DocumentImagePaste
{
public:
    explicit DocumentImagePaste(DocumentImageStore& images);

    // Stores the image and returns the format reference to insert, or an
    // empty string with the reason in `error`.
    QString storedReference(const QImage& image, QString* error);

    // Rewrites every `<img src="data:image/…;base64,…">` of a pasted
    // fragment into a reference to a stored picture. One the program cannot
    // read is **left alone** rather than rewritten: it draws as a missing
    // image, which is honest, and nothing else about the paste is lost.
    QString importDataUriImages(const QString& html);

private:
    DocumentImageStore& m_images;
};
