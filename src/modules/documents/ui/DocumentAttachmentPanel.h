#pragma once

#include "modules/documents/domain/DocumentAttachment.h"

#include <QList>
#include <QString>
#include <QWidget>

class DocumentAttachmentRepository;
class QLabel;
class QPushButton;
class QTableWidget;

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

    void    reload();
    QString selectedAttachmentId() const;

signals:
    void addRequested();
    void uploadRequested(const QString& attachmentId);
    void openRequested(const QString& attachmentId);
    void saveAsRequested(const QString& attachmentId);
    void removeRequested(const QString& attachmentId);
    void versionsRequested(const QString& attachmentId);

private:
    void fillTable();
    void updateButtons();

    DocumentAttachmentRepository& m_attachments;

    QLabel*       m_heading  = nullptr;
    QTableWidget* m_table    = nullptr;
    QPushButton*  m_addButton      = nullptr;
    QPushButton*  m_uploadButton   = nullptr;
    QPushButton*  m_openButton     = nullptr;
    QPushButton*  m_saveAsButton   = nullptr;
    QPushButton*  m_removeButton   = nullptr;
    QPushButton*  m_versionsButton = nullptr;

    QList<DocumentAttachment> m_loaded;
    QString                   m_pageId;
    bool                      m_editable = false;
};
