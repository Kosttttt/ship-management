#pragma once

#include "modules/documents/domain/DocumentSpace.h"

#include <QList>
#include <QString>
#include <QStringList>
#include <QWidget>

class QLabel;
class QPushButton;
class QToolButton;
class QTreeWidget;

// One row of the middle column's contents list: a folder, a document, or a
// section (documents-discoverability-spec.md §5).
struct DocumentOverviewEntry {
    QString   id;
    QString   name;
    bool      isFolder = false;
    SpaceKind kind     = SpaceKind::Unset;

    // Rev N, or 0 when it has never been published — shown as nothing rather
    // than as "Rev 0".
    int revision = 0;
};

// **What the middle column shows when a folder, a document or an empty
// library is selected** (documents-discoverability-spec.md §5): what is
// there, and the next step.
//
// §1 is why it exists. Selecting the SMS manual used to show "This document
// has no pages yet" whether or not it had any, and selecting a folder showed
// two counts and nothing to press. Both left the reader with no way forward
// except a right-click whose contents they could not predict.
//
// It replaces the plain folder QLabel of step 3b. It shows and it reports;
// every button is carried out by the screen, through the same actions §3's
// toolbar uses.
class DocumentOverviewView : public QWidget
{
    Q_OBJECT

public:
    explicit DocumentOverviewView(QWidget* parent = nullptr);

    // A folder: its path, what is in it, and New folder / New document here.
    void showFolder(const QStringList& trail, const QList<DocumentOverviewEntry>& contents);

    // A Manual or a Collection: its kind and revision, and its table of
    // contents. `sections` empty is the real "nothing in it yet" — and only
    // then does the message say so (§5, fixing §1's bug).
    void showDocument(const QStringList& trail, const DocumentSpace& document, int revision,
                      const QString& revisionDate,
                      const QList<DocumentOverviewEntry>& sections);

    // §5: "This library is empty." with New folder and New document ▾.
    void showEmptyLibrary();

    // Nothing selected, which is not the same as an empty library.
    void showMessage(const QString& message);

    // Whether the write buttons apply at all — greyed on a company library
    // read from a vessel (§4 of the library spec).
    void setEditable(bool editable);

signals:
    void newFolderRequested();
    void newDocumentRequested(SpaceKind kind);

    // New section / New page, named for whichever this document holds.
    void newChildRequested();

    void publishRevisionRequested();
    void revisionsRequested();

    // A row of the contents list was double-clicked: the screen selects it
    // in the tree, which is what makes the list a way of getting about.
    void entryActivated(const QString& id, bool isFolder);

private:
    void setButtons(bool folderButtons, bool childButton, bool manualButtons);
    void fill(const QList<DocumentOverviewEntry>& entries, const QString& emptyMessage);
    void applyEnabled();

    QLabel*      m_breadcrumb = nullptr;
    QLabel*      m_heading    = nullptr;
    QLabel*      m_subtitle   = nullptr;
    QTreeWidget* m_contents   = nullptr;
    QLabel*      m_empty      = nullptr;

    QPushButton* m_newFolder      = nullptr;
    QToolButton* m_newDocument    = nullptr;
    QPushButton* m_newChild       = nullptr;
    QPushButton* m_publishRevision = nullptr;
    QPushButton* m_revisions       = nullptr;

    bool m_editable = false;
};
