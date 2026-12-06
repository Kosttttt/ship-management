#pragma once

#include "core/LookupItem.h"
#include "modules/documents/domain/DocumentControl.h"
#include "modules/documents/service/DocumentPublisher.h"

#include <QDialog>
#include <QList>
#include <QString>

class DocumentRevisionLineFields;
class QPlainTextEdit;
class QPushButton;

// Publish… for a Collection page, and Publish revision… for a whole manual
// (document-management-spec.md §6.2).
//
// One dialog for both, because what differs is small and explicit: a manual
// shows the list of what the revision will cover and insists on a note; a
// collection page asks for one and does not mind. Two dialogs that must stay
// consistent about publishing eventually are not.
class DocumentPublishDialog : public QDialog
{
    Q_OBJECT

public:
    // A Collection page: its title, and the number it is about to get.
    //
    // `changeTypes` is the DOCUMENT_CHANGE_TYPE list, which §3.2 made a
    // required field of every publish dialog.
    static DocumentPublishDialog* forPage(const QString& pageTitle, int nextNumber,
                                          const QList<LookupItem>& changeTypes,
                                          QWidget*                 parent);

    // A manual: its name, the new Rev number, and everything the revision
    // will cover.
    static DocumentPublishDialog* forManual(const QString& spaceName, int nextNumber,
                                            const QList<LookupItem>&                       changeTypes,
                                            const QList<DocumentPublisher::PendingChange>& changes,
                                            QWidget* parent);

    // A File document: the newest uploaded version becomes its current
    // revision (document-library-spec.md §3, and §3.2 of the register spec
    // for the two fields).
    static DocumentPublishDialog* forFile(const QString& documentName, int nextNumber,
                                          const QList<LookupItem>& changeTypes,
                                          QWidget*                 parent);

    QString note() const;

    // §3.2's revision line, as the dialog was filled in. The publishers
    // refuse an incomplete one; Publish is greyed until it is complete, so
    // this is normally already answered.
    DocumentRevisionControl control() const;

signals:
    // Compare with published, asked for one of the pages this revision
    // covers (document-history-spec.md §4.1). The dialog has no way to read
    // a page, and should not: it says which one was asked about and lets
    // whoever opened it answer.
    void compareRequested(const QString& pageId);

private:
    DocumentPublishDialog(const QString& heading, const QString& explanation,
                          const QString& willBe, const QList<LookupItem>& changeTypes,
                          bool noteRequired, QWidget* parent);

    void buildChangeList(const QList<DocumentPublisher::PendingChange>& changes);
    void updateOkState();

    bool            m_noteRequired = false;
    QPlainTextEdit* m_noteEdit     = nullptr;
    QPushButton*    m_okButton     = nullptr;

    // §3.2's two fields, shared with the other publish dialogs.
    DocumentRevisionLineFields* m_revisionLine = nullptr;
};
