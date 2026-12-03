#include "modules/documents/ui/DocumentPageEditor.h"

#include "modules/documents/ui/DocumentEditorToolbar.h"
#include "modules/documents/ui/DocumentRichEdit.h"

#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QToolBar>
#include <QVBoxLayout>

DocumentPageEditor::DocumentPageEditor(DocumentImageStore& images, QWidget* parent)
    : QWidget(parent)
{
    m_titleEdit = new QLineEdit(this);
    m_titleEdit->setObjectName(QStringLiteral("pageTitleEdit"));

    m_editor = new DocumentRichEdit(images, this);
    m_editor->setObjectName(QStringLiteral("documentEditor"));
    m_toolbar = new DocumentEditorToolbar(m_editor, this);

    auto* saveButton = new QPushButton(tr("&Save"), this);
    saveButton->setObjectName(QStringLiteral("savePageButton"));
    auto* cancelButton = new QPushButton(tr("Cancel"), this);
    cancelButton->setObjectName(QStringLiteral("cancelEditButton"));

    auto* buttons = new QHBoxLayout;
    buttons->setContentsMargins(0, 0, 0, 0);
    buttons->addStretch();
    buttons->addWidget(saveButton);
    buttons->addWidget(cancelButton);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_titleEdit);
    layout->addWidget(m_toolbar->bar());
    layout->addWidget(m_editor, 1);
    layout->addLayout(buttons);

    connect(saveButton, &QPushButton::clicked, this, &DocumentPageEditor::saveRequested);
    connect(cancelButton, &QPushButton::clicked, this, &DocumentPageEditor::cancelled);
}

void DocumentPageEditor::startFrom(const QString& title, const QString& content)
{
    m_titleEdit->setText(title);
    m_editor->setHtml(content);
    m_editor->setFocus();
}

QString DocumentPageEditor::title() const
{
    return m_titleEdit->text().trimmed();
}

QString DocumentPageEditor::content() const
{
    return m_editor->toHtml();
}
