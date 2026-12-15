#include "modules/documents/ui/DocumentNewDialog.h"

#include "modules/documents/domain/DocumentWords.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>

namespace {

// One choice: the kind's own word for the button, and its explanation
// underneath, indented to the button's text so the two read as one block.
QRadioButton* addChoice(QVBoxLayout* into, SpaceKind kind, QWidget* parent)
{
    auto* button = new QRadioButton(DocumentWords::kindCapitalised(kind), parent);
    button->setObjectName(QStringLiteral("kind%1").arg(static_cast<int>(kind)));
    into->addWidget(button);

    auto* explanation = new QLabel(DocumentWords::kindExplanation(kind), parent);
    explanation->setWordWrap(true);
    explanation->setEnabled(false); // quieter than the choice it explains
    explanation->setContentsMargins(22, 0, 0, 6);
    into->addWidget(explanation);

    return button;
}

} // namespace

DocumentNewDialog::DocumentNewDialog(const QString& where, SpaceKind preselected,
                                     QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(where.isEmpty() ? tr("New document")
                                   : tr("New document in '%1'").arg(where));
    setObjectName(QStringLiteral("newDocumentDialog"));

    auto* layout = new QVBoxLayout(this);

    auto* kinds       = new QGroupBox(tr("What kind of document?"), this);
    auto* kindsLayout = new QVBoxLayout(kinds);
    m_manual          = addChoice(kindsLayout, SpaceKind::Manual, this);
    m_collection      = addChoice(kindsLayout, SpaceKind::Collection, this);
    m_file            = addChoice(kindsLayout, SpaceKind::File, this);
    layout->addWidget(kinds);

    auto* form = new QFormLayout;
    m_title    = new QLineEdit(this);
    m_title->setObjectName(QStringLiteral("newDocumentTitle"));
    form->addRow(tr("Title"), m_title);

    m_number = new QLineEdit(this);
    m_number->setObjectName(QStringLiteral("newDocumentNumber"));
    // §4: optional. The register's §2 settled that the number is free text
    // with no format enforced, because the company scheme is inconsistent —
    // so there is nothing to validate here either.
    m_number->setPlaceholderText(tr("optional, e.g. SMM-01"));
    form->addRow(tr("Number"), m_number);
    layout->addLayout(form);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_create      = buttons->addButton(tr("Create"), QDialogButtonBox::AcceptRole);
    m_create->setObjectName(QStringLiteral("createDocumentButton"));
    m_create->setDefault(true);
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    // Create stays off until there is both a kind and a title. A dialog whose
    // button is there to be pressed and then complains is a dialog that asked
    // the question badly.
    for (QRadioButton* button : {m_manual, m_collection, m_file}) {
        connect(button, &QRadioButton::toggled, this, &DocumentNewDialog::updateCreateButton);
    }
    connect(m_title, &QLineEdit::textChanged, this, &DocumentNewDialog::updateCreateButton);

    switch (preselected) {
    case SpaceKind::Manual:
        m_manual->setChecked(true);
        break;
    case SpaceKind::Collection:
        m_collection->setChecked(true);
        break;
    case SpaceKind::File:
        m_file->setChecked(true);
        break;
    case SpaceKind::Unset:
        break;
    }

    // The title is what the reader came to type, whichever way they arrived.
    m_title->setFocus();
    updateCreateButton();
}

void DocumentNewDialog::updateCreateButton()
{
    m_create->setEnabled(kind() != SpaceKind::Unset && !title().isEmpty());
}

SpaceKind DocumentNewDialog::kind() const
{
    if (m_manual->isChecked()) {
        return SpaceKind::Manual;
    }
    if (m_collection->isChecked()) {
        return SpaceKind::Collection;
    }
    if (m_file->isChecked()) {
        return SpaceKind::File;
    }
    return SpaceKind::Unset;
}

QString DocumentNewDialog::title() const
{
    return m_title->text().trimmed();
}

QString DocumentNewDialog::documentNumber() const
{
    return m_number->text().trimmed();
}
