#include "modules/documents/ui/DocumentReviewDialog.h"

#include "widgets/HouseDateEdit.h"

#include <QDateEdit>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

DocumentReviewDialog::DocumentReviewDialog(const QString& documentName, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Record a review"));
    setObjectName(QStringLiteral("documentReviewDialog"));
    setModal(true);

    auto* explanation = new QLabel(
        tr("Records that '%1' was reviewed and needs no change. The next review date is "
           "counted from this day.\n\nIf the review found something to change, publish a new "
           "revision instead — that is the record of it.")
            .arg(documentName),
        this);
    explanation->setWordWrap(true);
    explanation->setObjectName(QStringLiteral("documentReviewExplanation"));

    m_date = new QDateEdit(this);
    m_date->setObjectName(QStringLiteral("reviewDateEdit"));
    m_date->setCalendarPopup(true);
    HouseDateEdit::apply(m_date);
    m_date->setDate(QDate::currentDate());
    // A review cannot have happened tomorrow. The upper bound is here rather
    // than in the repository because it is a typing slip, not a rule about
    // records: a date in the past is perfectly ordinary.
    m_date->setMaximumDate(QDate::currentDate());

    m_note = new QPlainTextEdit(this);
    m_note->setObjectName(QStringLiteral("reviewNoteEdit"));
    m_note->setMaximumHeight(90);
    m_note->setPlaceholderText(tr("Optional — what was checked"));

    auto* form = new QFormLayout;
    form->addRow(tr("Reviewed on:"), m_date);
    form->addRow(tr("Note:"), m_note);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Record"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(explanation);
    layout->addLayout(form);
    layout->addWidget(buttons);
    resize(460, 300);
}

QDate DocumentReviewDialog::reviewedOn() const
{
    return m_date->date();
}

QString DocumentReviewDialog::note() const
{
    return m_note->toPlainText().trimmed();
}
