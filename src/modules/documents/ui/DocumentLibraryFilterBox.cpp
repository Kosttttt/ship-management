#include "modules/documents/ui/DocumentLibraryFilterBox.h"

#include <QKeyEvent>

DocumentLibraryFilterBox::DocumentLibraryFilterBox(QWidget* parent)
    : QLineEdit(parent)
{
    setObjectName(QStringLiteral("libraryFilterBox"));
    setPlaceholderText(tr("Filter library"));
    setClearButtonEnabled(true);
    setToolTip(tr("Narrow the tree to names containing this text. Esc clears it."));
}

void DocumentLibraryFilterBox::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape && !text().isEmpty()) {
        clear();
        event->accept();
        return;
    }
    QLineEdit::keyPressEvent(event);
}
