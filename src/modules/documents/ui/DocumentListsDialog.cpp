#include "modules/documents/ui/DocumentListsDialog.h"

#include "modules/documents/ui/DocumentListsPanel.h"
#include "modules/documents/ui/DocumentWidgetState.h"

#include <QDialogButtonBox>
#include <QVBoxLayout>

DocumentListsDialog::DocumentListsDialog(LookupItemRepository& lookups, bool isOffice,
                                         QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Lists"));
    setObjectName(QStringLiteral("documentListsDialog"));
    setModal(true);

    // The editors themselves are DocumentListsPanel's, because Settings shows
    // the same ones (documents-editor-fixes-spec.md §3.5). This is the dialog
    // around them and nothing else.
    auto* panel = new DocumentListsPanel(lookups, isOffice, this);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(panel, 1);
    layout->addWidget(buttons);

    DocumentWidgetState::rememberSize(this, QStringLiteral("documentLists"));
}
