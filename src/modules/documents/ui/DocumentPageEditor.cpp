#include "modules/documents/ui/DocumentPageEditor.h"

#include "modules/documents/ui/DocumentBoxes.h"
#include "modules/documents/ui/DocumentEditorToolbar.h"
#include "modules/documents/ui/DocumentTableTools.h"
#include "modules/documents/ui/DocumentRichEdit.h"

#include <QKeyEvent>
#include <QMenu>
#include <QToolBar>
#include <QVBoxLayout>

DocumentPageEditor::DocumentPageEditor(DocumentImageStore& images, QWidget* parent)
    : QWidget(parent)
{
    m_editor = new DocumentRichEdit(images, this);
    m_editor->setObjectName(QStringLiteral("documentEditor"));
    m_toolbar = new DocumentEditorToolbar(m_editor, this);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_toolbar->bar());
    // §3's contextual table bar, under the toolbar. It hides itself unless
    // the cursor is in a table.
    layout->addWidget(m_toolbar->tableBar());
    layout->addWidget(m_editor, 1);

    connect(m_editor, &DocumentRichEdit::textChanged, this, [this] {
        if (!m_opening) {
            emit contentChanged();
        }
    });

    // §3, §5: the right-click menu offers the same table items as the bar,
    // and a box's own two items. Each class adds what it knows about, so
    // this stays one line per thing rather than a menu built here.
    connect(m_editor, &DocumentRichEdit::contextMenuBuilding, this, [this](QMenu* menu) {
        m_toolbar->tableTools()->addItemsTo(menu);
        DocumentBoxes::addItemsTo(menu, m_editor);
    });
}

void DocumentPageEditor::setReadingMode(bool on)
{
    // The icon bar and the contextual table bar both go. The table bar is
    // asked for explicitly rather than left to follow the cursor: §3 wants
    // the report to say whether it comes back inside reading mode, and the
    // answer is no — it is hidden while reading mode is on and returns
    // when the reader leaves.
    m_toolbar->bar()->setVisible(!on);
    m_toolbar->tableTools()->setSuppressed(on);
    m_readingMode = on;
    m_editor->setReadingMode(on);
}

void DocumentPageEditor::startFrom(const QString& content)
{
    m_opening = true;
    m_editor->setHtml(content);
    m_opening = false;

    // Read back rather than kept from the argument: the rich-text editor
    // rewrites the HTML it is given, so comparing the caller's string against
    // what the editor holds would report a change on every page that was
    // merely opened.
    m_openedContent = m_editor->toHtml();

    m_editor->setFocus();
}

QString DocumentPageEditor::content() const
{
    return m_editor->toHtml();
}

bool DocumentPageEditor::hasUnsavedEdits() const
{
    return m_editor->toHtml() != m_openedContent;
}

void DocumentPageEditor::keyPressEvent(QKeyEvent* event)
{
    if (event->matches(QKeySequence::Save)) {
        emit saveRequested();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}
