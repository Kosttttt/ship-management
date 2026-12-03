#include "modules/documents/ui/DocumentLibraryPanel.h"

#include "modules/documents/ui/DocumentLibrarySelector.h"
#include "modules/documents/ui/DocumentLibraryTree.h"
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
{
    m_body             = new QWidget(this);
    auto* bodyLayout   = new QVBoxLayout(m_body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    if (selector != nullptr) {
        selector->setParent(m_body);
        bodyLayout->addWidget(selector);
    }
    if (tree != nullptr) {
        tree->setParent(m_body);
        bodyLayout->addWidget(tree, 1);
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
    connect(m_foldButton, &QToolButton::clicked, this, [this](bool folded) {
        setFolded(folded);
        // Written only when the reader decides it, never when the screen
        // redraws — otherwise "remembered" would mean "whatever happened
        // last".
        DocumentWidgetState::setFoldedState(foldKey(), folded);
    });

    // Open the first time anybody ever looks at this screen: a library you
    // cannot see is not much of a library.
    setFolded(DocumentWidgetState::foldedState(foldKey(), /*defaultFolded=*/false));
}

void DocumentLibraryPanel::setFolded(bool folded)
{
    m_folded = folded;
    m_body->setVisible(!folded);
    m_foldButton->setChecked(folded);
    m_foldButton->setText(folded ? tr("▸ Library") : tr("◂"));

    // Folded, the column is the width of its own button and the splitter
    // hands the rest to the page. Unfolded, it goes back to whatever width
    // the reader dragged it to (DocumentWidgetState remembers that
    // separately).
    setMaximumWidth(folded ? m_foldButton->sizeHint().width() + 8 : QWIDGETSIZE_MAX);
}
