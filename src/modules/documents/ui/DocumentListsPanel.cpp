#include "modules/documents/ui/DocumentListsPanel.h"

#include "widgets/LookupListEditor.h"

#include <QLabel>
#include <QTabWidget>
#include <QVBoxLayout>

DocumentListsPanel::DocumentListsPanel(LookupItemRepository& lookups, bool isOffice,
                                       QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("documentListsPanel"));

    // Two tabs rather than two panels side by side: they are separate lists
    // that are each edited on their own, and a tab says so without a caption.
    auto* tabs = new QTabWidget(this);
    tabs->setObjectName(QStringLiteral("documentListsTabs"));

    auto* departments = new LookupListEditor(lookups, LookupList::documentDepartment(),
                                             tr("department"), isOffice, tabs);
    auto* changeTypes = new LookupListEditor(lookups, LookupList::documentChangeType(),
                                             tr("change type"), isOffice, tabs);

    tabs->addTab(departments, tr("Owner departments"));
    tabs->addTab(changeTypes, tr("Change types"));

    auto* explanation = new QLabel(
        isOffice
            // §4, said once at the top rather than in five tooltips.
            ? tr("Retiring an entry keeps it on everything that already names it and stops it "
                 "being offered for a new choice. Renaming is for fixing a spelling: it "
                 "changes the name everywhere, including on published revisions.")
            : tr("These lists are kept at the office and are read-only on board."),
        this);
    explanation->setWordWrap(true);
    explanation->setObjectName(QStringLiteral("documentListsExplanation"));

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(explanation);
    layout->addWidget(tabs, 1);
}
