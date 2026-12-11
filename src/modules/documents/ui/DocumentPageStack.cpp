#include "modules/documents/ui/DocumentPageStack.h"

#include "modules/documents/ui/DocumentPageEditor.h"
#include "modules/documents/ui/DocumentRichEdit.h"

#include <QStackedWidget>
#include <QVBoxLayout>

namespace {

// The order the two views sit in. Named, not counted.
constexpr int kReadingPage = 0;
constexpr int kEditingPage = 1;

} // namespace

DocumentPageStack::DocumentPageStack(DocumentImageStore& images, QWidget* parent)
    : QWidget(parent)
{
    m_reader = new DocumentRichEdit(images, this);
    m_reader->setObjectName(QStringLiteral("documentReader"));
    m_reader->setReadOnly(true);

    m_editorPage = new DocumentPageEditor(images, this);

    m_stack = new QStackedWidget(this);
    m_stack->setObjectName(QStringLiteral("documentPageStack"));
    m_stack->insertWidget(kReadingPage, m_reader);
    m_stack->insertWidget(kEditingPage, m_editorPage);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_stack);
}

void DocumentPageStack::editOn(const QString& content)
{
    m_editorPage->startFrom(content);
    m_stack->setCurrentIndex(kEditingPage);
}

void DocumentPageStack::read(const QString& html)
{
    m_reader->setHtml(html);
    m_stack->setCurrentIndex(kReadingPage);
}

void DocumentPageStack::clear()
{
    m_reader->clear();
    m_stack->setCurrentIndex(kReadingPage);
}

void DocumentPageStack::showPreview(const QString& content)
{
    m_previewing = true;
    read(content);
}

void DocumentPageStack::backToEditing()
{
    m_previewing = false;
    m_stack->setCurrentIndex(kEditingPage);
}

bool DocumentPageStack::isEditing() const
{
    return m_stack->currentIndex() == kEditingPage;
}

DocumentRichEdit* DocumentPageStack::currentEditor() const
{
    return isEditing() ? m_editorPage->editor() : m_reader;
}

void DocumentPageStack::setPageNumber(const QString& number)
{
    m_editorPage->editor()->setPageNumber(number);
    m_reader->setPageNumber(number);
}

QString DocumentPageStack::content() const
{
    return m_editorPage->content();
}
