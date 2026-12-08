#include "modules/documents/ui/DocumentLibraryPanel.h"

#include "modules/documents/ui/DocumentLibrarySelector.h"
#include "modules/documents/ui/DocumentLibraryFilterBox.h"
#include "modules/documents/ui/DocumentLibraryToolbar.h"
#include "modules/documents/ui/DocumentLibraryTree.h"
#include "modules/documents/ui/DocumentLibraryTreeActions.h"
#include "modules/documents/ui/DocumentWidgetState.h"

#include <QHBoxLayout>
#include <QToolButton>
#include <QVBoxLayout>

QString DocumentLibraryPanel::foldKey()
{
    return QStringLiteral("library");
}

DocumentLibraryPanel::DocumentLibraryPanel(DocumentLibrarySelector* selector,
                                           DocumentLibraryTree* tree, QWidget* parent)
    : QWidget(parent)
    , m_tree(tree)
{
    m_body             = new QWidget(this);
    auto* bodyLayout   = new QVBoxLayout(m_body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    if (selector != nullptr) {
        selector->setParent(m_body);
        bodyLayout->addWidget(selector);
    }

    // §3: "Directly under the Library drop-down, always visible."
    m_toolbar = new DocumentLibraryToolbar(m_body);
    bodyLayout->addWidget(m_toolbar);

    // documents-editor-redesign-spec.md §8: the filter box sits between the
    // toolbar and the tree, because it is about the tree and not about the
    // library as a whole.
    m_filterBox = new DocumentLibraryFilterBox(m_body);
    bodyLayout->addWidget(m_filterBox);

    if (tree != nullptr) {
        tree->setParent(m_body);
        bodyLayout->addWidget(tree, 1);
        connect(m_filterBox, &QLineEdit::textChanged, tree,
                &DocumentLibraryTree::applyFilter);
    }

    m_foldButton = new QToolButton(this);
    m_foldButton->setObjectName(QStringLiteral("foldLibraryButton"));
    m_foldButton->setAutoRaise(true);
    m_foldButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_foldButton->setCheckable(true);

    // At the bottom of the column, where §5's drawing puts it, and on its
    // own row so it is still there when everything above it is hidden.
    auto* foldRow = new QHBoxLayout;
    foldRow->setContentsMargins(0, 0, 0, 0);
    foldRow->addWidget(m_foldButton);
    foldRow->addStretch();

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_body, 1);
    layout->addLayout(foldRow);

    // clicked, not toggled: setFolded() sets the check state itself, and
    // toggled would make that look like a choice the reader had made.
    connect(m_foldButton, &QToolButton::clicked, this,
            [this](bool folded) { setFoldedByUser(folded); });

    if (m_tree != nullptr) {
        // Every New item names where it would create, so the toolbar follows
        // the selection — and the library's shape, since a rename changes
        // what the item should say (§3).
        connect(m_tree, &DocumentLibraryTree::nodeSelected, this,
                [this] { updateToolbar(); });
        connect(m_tree, &DocumentLibraryTree::libraryChanged, this,
                [this] { updateToolbar(); });

        // §2: the buttons reach the same implementations the right-click menu
        // reaches, through the tree, which holds the selection and the
        // reload.
        connect(m_toolbar, &DocumentLibraryToolbar::newFolderRequested, m_tree->actions(),
                &DocumentLibraryTreeActions::newFolder);
        connect(m_toolbar, &DocumentLibraryToolbar::newDocumentRequested, m_tree->actions(),
                &DocumentLibraryTreeActions::newDocument);
        connect(m_toolbar, &DocumentLibraryToolbar::newChildRequested, m_tree->actions(),
                &DocumentLibraryTreeActions::newChild);
        connect(m_toolbar, &DocumentLibraryToolbar::newGrandChildRequested, m_tree->actions(),
                &DocumentLibraryTreeActions::newGrandChild);
        connect(m_toolbar, &DocumentLibraryToolbar::renameRequested, m_tree->actions(),
                &DocumentLibraryTreeActions::renameSelected);
        connect(m_toolbar, &DocumentLibraryToolbar::moveRequested, m_tree->actions(),
                &DocumentLibraryTreeActions::moveSelected);
        connect(m_toolbar, &DocumentLibraryToolbar::deleteRequested, m_tree->actions(),
                &DocumentLibraryTreeActions::deleteSelected);
        connect(m_toolbar, &DocumentLibraryToolbar::standardFoldersRequested, m_tree->actions(),
                &DocumentLibraryTreeActions::editStandardStructure);
        connect(m_toolbar, &DocumentLibraryToolbar::applyStandardFoldersRequested, m_tree->actions(),
                &DocumentLibraryTreeActions::applyStandardFolders);
    }
    connect(m_toolbar, &DocumentLibraryToolbar::resetLayoutRequested, this,
            &DocumentLibraryPanel::resetLayoutRequested);

    // Open the first time anybody ever looks at this screen: a library you
    // cannot see is not much of a library.
    setFolded(DocumentWidgetState::foldedState(foldKey(), /*defaultFolded=*/false));
    updateToolbar();
}

void DocumentLibraryPanel::updateToolbar()
{
    if (m_tree == nullptr) {
        return;
    }
    m_toolbar->update(m_tree->selectedNode(), m_tree->targets(), m_tree->libraryEditable(),
                      m_tree->isOfficeInstallation(), m_tree->isCompanyLibrary());
}

void DocumentLibraryPanel::setFoldedByUser(bool folded)
{
    // Written only when the reader decides it, never when the screen redraws
    // — otherwise "remembered" would mean "whatever happened last".
    DocumentWidgetState::setFoldedState(foldKey(), folded);
    setFolded(folded);
}

void DocumentLibraryPanel::setFolded(bool folded)
{
    m_folded = folded;
    m_body->setVisible(!folded);
    m_foldButton->setChecked(folded);

    // §6: a folded panel leaves a **labelled** button, not a bare arrow —
    // "▸ Library" says what comes back.
    m_foldButton->setText(folded ? tr("▸ Library") : tr("◂ Library"));
    m_foldButton->setToolTip(folded ? tr("Show the library") : tr("Hide the library"));

    // Folded, the column is the width of its own button and the splitter
    // hands the rest to the page. Unfolded, it goes back to whatever width
    // the reader dragged it to (DocumentWidgetState remembers that
    // separately).
    setMaximumWidth(folded ? m_foldButton->sizeHint().width() + 8 : QWIDGETSIZE_MAX);
}
