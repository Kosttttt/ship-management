#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

class QAbstractItemModel;
class DocumentRegisterReader;
class DocumentRegisterView;

// **Filling the register and exporting it**
// (document-control-register-spec.md §3.7).
//
// Beside the other action classes in this folder for the reason step 3c set
// out: the screen says *when* the register is shown, and this says what goes
// in it and what Export CSV… writes. A screen that also held the file dialog
// and the CSV rows would be the fourth thing DocumentsWidget does, and
// CLAUDE.md §9 has already been spent once on that file.
class DocumentRegisterActions : public QObject
{
    Q_OBJECT

public:
    DocumentRegisterActions(DocumentRegisterReader& reader, DocumentRegisterView* view,
                            QObject* parent = nullptr);

    // Re-reads the library and puts it in the table. `includeArchived` is
    // §3.5's "Show archived" — the same setting the tree uses, so the two
    // columns never disagree about whether a withdrawn document exists.
    void refresh(const QString& vesselId, const QString& libraryName, bool includeArchived);

    // Export CSV… (§3.7): "the existing `core/CsvFile`". It writes what the
    // register is **showing** — the filter row included — because a register
    // somebody has narrowed down to one department is the list they meant to
    // hand over.
    void exportCsv();

    // The heading row and one line per row **as the table is showing them**,
    // which is what exportCsv() writes. Separate and public so that what
    // lands in the file can be read in a test: a file dialog cannot be
    // opened in one, and the content is the part worth checking (§9).
    static QList<QStringList> csvTableOf(const QAbstractItemModel* shown);

private:
    DocumentRegisterReader& m_reader;
    DocumentRegisterView*   m_view = nullptr;
};
