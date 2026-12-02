#pragma once

#include <QByteArray>
#include <QString>

// Getting an attached file out of the database and onto the computer
// (document-attachments-search-spec.md §1.4).
//
// **There is no file to open in place** — the bytes are in the database, which
// is the whole point of storing them there. So Open writes a copy into a
// folder of the program's own and opens that, and the user is told it is a
// copy: a change made to it would otherwise be lost silently, which is the
// worst way to lose a change to a controlled form.
//
// The folder is **passed in, never guessed**. That is the rule this project
// learned the hard way (CLAUDE.md §10.1, where a path worked out from outside
// the program destroyed a real database): only main() passes the real one,
// and every test passes a QTemporaryDir.
class DocumentAttachmentFiles
{
public:
    explicit DocumentAttachmentFiles(const QString& temporaryRoot);

    // Writes the bytes into the temporary folder and reports where. Each
    // version gets a folder of its own under it, named by the version's id,
    // so that opening v1 and v2 of one form does not have them overwrite
    // each other — and so that a file still open in another program never
    // blocks the next copy.
    bool writeTemporaryCopy(const QString& versionId, const QString& fileName,
                            const QByteArray& data, QString* writtenPath = nullptr);

    // The same, and then opens it in whatever the computer uses for that kind
    // of file. Separated so that everything except the launch can be tested.
    bool openCopy(const QString& versionId, const QString& fileName, const QByteArray& data,
                  QString* writtenPath = nullptr);

    // Save as… — wherever the user picked, which is the one case where this
    // class writes outside its own folder.
    bool saveAs(const QString& targetPath, const QByteArray& data);

    // Throws away every copy this program has written. Called when the
    // program closes and again at the next start (§1.4): a crash leaves
    // copies behind, and the next start is the only chance to notice.
    //
    // Reports how many files went, which is what the test asserts on.
    bool cleanUp(int* removedFiles = nullptr);

    QString temporaryRoot() const { return m_root; }

    // What the screen tells the user after Open (§1.4), in one place so the
    // wording cannot drift between the list and the Versions dialog.
    static QString openedCopyNotice();

    QString errorString() const { return m_errorString; }

private:
    QString m_root;
    QString m_errorString;
};
