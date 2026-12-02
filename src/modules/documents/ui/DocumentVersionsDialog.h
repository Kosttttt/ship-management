#pragma once

#include "modules/documents/domain/DocumentAttachment.h"

#include <QDialog>
#include <QList>
#include <QString>

class DocumentAttachmentActions;
class DocumentAttachmentVersions;
class QPushButton;
class QTableWidget;

// Versions… — every version of one attached file, newest first, each of which
// can be opened or saved (document-attachments-search-spec.md §1.1, §1.4).
//
// Read-only: nothing is uploaded or removed from here. Opening and saving go
// back through DocumentAttachmentActions, so that "Open writes a copy and
// says so" is written once and not once per screen.
class DocumentVersionsDialog : public QDialog
{
    Q_OBJECT

public:
    DocumentVersionsDialog(DocumentAttachmentVersions& versions,
                           DocumentAttachmentActions& actions, QWidget* parent = nullptr);

    // Fills the list for one attachment. False when it could not be read,
    // with the reason in errorString().
    bool showFor(const DocumentAttachment& attachment);

    QString errorString() const { return m_errorString; }

private:
    void    updateButtons();
    QString selectedVersionId() const;

    DocumentAttachmentVersions& m_versions;
    DocumentAttachmentActions&  m_actions;

    QTableWidget* m_table      = nullptr;
    QPushButton*  m_openButton = nullptr;
    QPushButton*  m_saveButton = nullptr;

    QList<DocumentAttachmentVersion> m_loaded;
    QString                          m_errorString;
};
