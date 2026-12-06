#pragma once

#include "modules/documents/data/DocumentLibraryScope.h"

#include <QList>
#include <QString>
#include <QWidget>

class QComboBox;

// The **Library** drop-down at the top of the left column
// (document-library-spec.md §5): Company, then each vessel this installation
// may see.
//
// Replaces DocumentSpacePanel, which listed spaces. The tree below lists the
// documents now, so this chooses only which library the tree is showing —
// and, on a vessel installation, there are exactly two entries in it, the
// Company library and the ship's own, because §4 says a vessel never learns
// another vessel's library exists.
//
// It is also why the window's own vessel selector stays hidden on Documents
// (§5, and IModule::usesVesselSelector): two controls choosing a vessel, able
// to disagree, would be worse than none.
class DocumentLibrarySelector : public QWidget
{
    Q_OBJECT

public:
    explicit DocumentLibrarySelector(DocumentLibraryScope& scope, QWidget* parent = nullptr);

    // Re-reads the libraries, keeping the chosen one if it is still there.
    // Called when the fleet changes.
    void reload();

    // Empty means the Company library. Never an invalid id: the drop-down
    // only ever holds libraries this installation may see.
    QString selectedVesselId() const;

    // What that library is called, for a heading that has to name it — the
    // register's (document-control-register-spec.md §3.7). Taken from the
    // drop-down rather than looked up again, so the two always agree.
    QString selectedName() const;

    // Chooses one by vessel id, as a search result in another library does.
    // Does nothing when it is not one of the entries.
    void select(const QString& vesselId);

signals:
    // The chosen library changed. An empty id is the Company library, which
    // is a real answer rather than "nothing chosen".
    void libraryChanged(const QString& vesselId);

private:
    DocumentLibraryScope& m_scope;

    QComboBox*             m_libraries = nullptr;
    QList<DocumentLibrary> m_loaded;
};
