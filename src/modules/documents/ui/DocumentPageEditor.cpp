#include "modules/documents/ui/DocumentPageEditor.h"

#include "modules/documents/ui/DocumentEditorToolbar.h"
#include "modules/documents/ui/DocumentRichEdit.h"

#include <QKeyEvent>
#include <QLineEdit>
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

    // §4: no Save / Cancel row at the bottom. The editor gets that space, and
    // the two buttons live in the header row above the page.
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_titleEdit);
    layout->addWidget(m_toolbar->bar());
    layout->addWidget(m_editor, 1);
}

void DocumentPageEditor::startFrom(const QString& title, const QString& content)
{
    m_titleEdit->setText(title);
    m_editor->setHtml(content);

    // Read back rather than kept from the arguments: the rich-text editor
    // rewrites the HTML it is given, so comparing the caller's string against
    // what the editor holds would report a change on every page that was
    // merely opened.
    m_openedTitle   = m_titleEdit->text();
    m_openedContent = m_editor->toHtml();

    m_editor->setFocus();
}

void DocumentPageEditor::selectTitle()
{
    m_titleEdit->setFocus();
    m_titleEdit->selectAll();
}

QString DocumentPageEditor::title() const
{
    return m_titleEdit->text().trimmed();
}

QString DocumentPageEditor::content() const
{
    return m_editor->toHtml();
}

bool DocumentPageEditor::hasUnsavedEdits() const
{
    return m_titleEdit->text() != m_openedTitle || m_editor->toHtml() != m_openedContent;
}

void DocumentPageEditor::keyPressEvent(QKeyEvent* event)
{
    if (event->matches(QKeySequence::Save)) {
        emit saveRequested();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Escape && event->modifiers() == Qt::NoModifier) {
        // Only reported. Whether anything is thrown away is the view's
        // question to ask (§4).
        emit cancelled();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}
