#pragma once

#include "modules/documents/domain/DocumentDraftSnapshot.h"
#include "modules/documents/domain/DocumentPage.h"

#include <QList>
#include <QString>
#include <QWidget>

class DocumentDraftSnapshots;
class DocumentImageStore;
class DocumentPageRepository;
class QPushButton;
class QTableWidget;

// **Earlier drafts**, the group above the published revisions in a page's
// History (documents-polish-before-import-spec.md §1).
//
// A piece of its own rather than more of DocumentHistoryDialog, which was
// already at the 300-line guideline (CLAUDE.md §9) — and because this group
// answers a different question. The revisions below it are the record of what
// the document *said*; these are working copies of what somebody was in the
// middle of writing.
//
// **It hides itself when there is nothing to show**, which is most pages most
// of the time. A History dialog that grew an empty table and three dead
// buttons for every page would be a worse dialog for the sake of a feature
// that had not happened yet.
class DocumentDraftHistoryPanel : public QWidget
{
    Q_OBJECT

public:
    DocumentDraftHistoryPanel(DocumentDraftSnapshots& snapshots, DocumentPageRepository& pages,
                              DocumentImageStore& images, QWidget* parent = nullptr);

    // Reads this page's earlier drafts and shows or hides accordingly. False
    // when they could not be read, with the reason in errorString().
    bool showFor(const DocumentPage& page, const QString& pageTitle, bool editable);

    // True once an earlier draft has been put back, so the screen that
    // opened the dialog re-reads the page.
    bool didRestore() const { return m_restored; }

    QString errorString() const { return m_errorString; }

    // How many are on offer — for the dialog, which hides this group when
    // there are none, and for a test.
    int count() const { return int(m_snapshotList.size()); }

private:
    // Re-reads the list for the page already set. Separate from showFor()
    // so a restore can refresh without forgetting that it happened.
    bool reload();

    void fillTable();
    void updateButtons();
    int  selectedRow() const;

    void viewSelected();
    void compareSelected();
    void restoreSelected();

    // "Before editing", "Before discarding", "Before restoring", "Before
    // import" — worded here and not in the database, which stores a code.
    static QString reasonText(DraftSnapshotReason reason);

    // The first line of the draft, as words rather than markup, so the
    // reader can tell one copy from another at a glance.
    static QString firstLineOf(const QString& content);

    DocumentDraftSnapshots& m_snapshots;
    DocumentPageRepository& m_pages;
    DocumentImageStore&     m_images;

    QTableWidget* m_table         = nullptr;
    QPushButton*  m_viewButton    = nullptr;
    QPushButton*  m_compareButton = nullptr;
    QPushButton*  m_restoreButton = nullptr;

    DocumentPage m_page;
    QString      m_pageTitle;
    bool         m_editable = false;
    bool         m_restored = false;

    QList<DocumentDraftSnapshot> m_snapshotList;
    QString                      m_errorString;
};
