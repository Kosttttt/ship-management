#pragma once

#include "modules/documents/domain/DocumentFileVersion.h"

#include <QDate>
#include <QDialog>
#include <QList>
#include <QString>

class DocumentFileActions;
class DocumentFilePublisher;
class QPushButton;
class QTableWidget;

// History — every version of one File document, newest first, each of which
// can be opened or saved (document-library-spec.md §5).
//
// The same dialog as DocumentVersionsDialog is for an attached file, and
// deliberately the same shape: read-only, nothing uploaded or published from
// here, and opening and saving go back through DocumentFileActions so that
// "Open writes a copy and says so" is written once and not once per screen.
//
// A row says which revision a version was published as, or that it is still
// pending — which is the whole reason the office looks at this list.
class DocumentFileHistoryDialog : public QDialog
{
    Q_OBJECT

public:
    DocumentFileHistoryDialog(DocumentFilePublisher& publisher, DocumentFileActions& actions,
                              QWidget* parent = nullptr);

    // Fills the list for one document. False when it could not be read, with
    // the reason in errorString().
    //
    // `currentRevisionDate` is what §3.4's "Superseded by Rev N · date" names:
    // the current revision's effective date, or the day it was published when
    // it has none. Worked out by the caller, which is the one that has the
    // revision in hand.
    bool showFor(const QString& documentId, const QString& documentName,
                 const QDate& currentRevisionDate);

    QString errorString() const { return m_errorString; }

private:
    void    updateButtons();
    QString selectedVersionId() const;

    DocumentFilePublisher& m_publisher;
    DocumentFileActions&   m_actions;

    QTableWidget* m_table      = nullptr;
    QPushButton*  m_openButton = nullptr;
    QPushButton*  m_saveButton = nullptr;

    QList<DocumentFileVersion> m_loaded;
    QString                    m_errorString;
};
