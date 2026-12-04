#pragma once

#include "modules/documents/domain/DocumentAttachment.h"

#include <QList>
#include <QString>
#include <QWidget>

class DocumentAttachmentRepository;
class QAction;
class QMenu;
class QPushButton;
class QTableWidget;
class QToolButton;

// The Attachments list under a page's content
// (document-attachments-search-spec.md §1.1).
//
// It shows the **draft** set — what the page will be published with — and
// marks what is unpublished about it: *new*, *new version*, *to be removed*
// (§1.2). A file on its way out is struck through, exactly as a page marked
// for withdrawal is in the tree, because it is the same idea.
//
// Open and Save as… are offered wherever the page is, including a space this
// installation may only read; Add, Upload and Remove are greyed there and
// refused by the repository as well (§1.5).
class DocumentAttachmentPanel : public QWidget
{
    Q_OBJECT

public:
    DocumentAttachmentPanel(DocumentAttachmentRepository& attachments,
                            QWidget*                     parent = nullptr);

    // Which page's files to show. An empty page id clears the list.
    void showFor(const QString& pageId, bool editable);

    // **Not a page**: a File document or a folder, which have no attachments
    // of their own (documents-discoverability-spec.md §6). The column folds
    // to a strip that says why, rather than vanishing — §1 records what
    // vanishing cost: the developer folded this column during the step 3b
    // check and had nothing left to click to bring it back.
    void showUnavailable(const QString& reason);

    void    reload();
    QString selectedAttachmentId() const;

    // §6: whether the column is a strip right now, and the way back. Driven
    // from the toggle above the page as well as from the strip itself.
    bool isFolded() const { return m_folded; }
    void setFoldedByUser(bool folded);

    // How many files the strip is reporting, for the toggle above the page,
    // which shows the same count (§6).
    int fileCount() const { return m_loaded.size(); }

signals:
    // The fold changed, so the toggle above the page can follow it.
    void foldChanged(bool folded);

    void addRequested();
    void uploadRequested(const QString& attachmentId);
    void openRequested(const QString& attachmentId);
    void saveAsRequested(const QString& attachmentId);
    void removeRequested(const QString& attachmentId);
    void versionsRequested(const QString& attachmentId);

private:
    void fillTable();
    void updateButtons();

    // §2.3: folded when the page has no files, and whenever the heading is
    // clicked. The heading always says how many there are.
    void setFolded(bool folded);

    // Remembered under this name (document-library-spec.md §5).
    static QString foldKey();

    DocumentAttachmentRepository& m_attachments;

    // §2.3: a foldable section. The heading is the toggle; the table and the
    // buttons are the body that folds.
    QToolButton*  m_heading    = nullptr;
    QWidget*      m_body       = nullptr;
    QTableWidget* m_table      = nullptr;
    QPushButton*  m_addButton  = nullptr;
    QToolButton*  m_menuButton = nullptr;
    QMenu*        m_fileMenu   = nullptr;

    // Everything that acts on the selected file, shared by the [...] menu
    // and a row's right-click menu.
    QAction* m_uploadButton   = nullptr;
    QAction* m_openButton     = nullptr;
    QAction* m_saveAsButton   = nullptr;
    QAction* m_removeButton   = nullptr;
    QAction* m_versionsButton = nullptr;

    QList<DocumentAttachment> m_loaded;
    QString                   m_pageId;
    bool                      m_editable = false;

    // Why there are no attachments here at all, when that is the case (§6).
    // Empty on a page, which is the ordinary state.
    QString m_unavailableReason;

    // Whether the section is folded. Kept here rather than read back from
    // the body widget, which reports itself invisible until the window is
    // shown.
    bool m_folded = true;
};
