#pragma once

#include <QDate>
#include <QDialog>
#include <QString>

class QDateEdit;
class QPlainTextEdit;

// **⋯ → Record review…** (document-control-register-spec.md §3.6): a review
// that found **no change needed**, as a date and a note.
//
// A review that *does* find a change needed is simply a new revision, so
// there is nothing to record and this dialog says so, rather than leaving
// somebody to record a review and then wonder whether to publish as well.
class DocumentReviewDialog : public QDialog
{
    Q_OBJECT

public:
    DocumentReviewDialog(const QString& documentName, QWidget* parent = nullptr);

    QDate   reviewedOn() const;
    QString note() const;

private:
    QDateEdit*      m_date = nullptr;
    QPlainTextEdit* m_note = nullptr;
};
