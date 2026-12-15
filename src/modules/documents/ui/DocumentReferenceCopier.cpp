#include "modules/documents/ui/DocumentReferenceCopier.h"

#include "modules/documents/domain/DocumentReference.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QMenu>
#include <QStatusBar>

DocumentReferenceCopier::DocumentReferenceCopier(QWidget* noticeHost, QObject* parent)
    : QObject(parent)
    , m_noticeHost(noticeHost)
{
}

// Asked of the window the screen is in rather than threaded down from the
// shell: the status bar belongs to MainWindow, a module must not include
// anything of the shell's (CLAUDE.md §5), and what is wanted here is a
// widget that Qt can find by type. Nothing happens when there is none.
void DocumentReferenceCopier::showNotice(const QString& text) const
{
    if (m_noticeHost == nullptr || m_noticeHost->window() == nullptr) {
        return;
    }
    if (auto* bar = m_noticeHost->window()->findChild<QStatusBar*>()) {
        // Long enough to read, short enough that it is gone before it is
        // mistaken for the window's usual line.
        bar->showMessage(tr("Copied: %1").arg(text), 4000);
    }
}

void DocumentReferenceCopier::setDocument(const DocumentSpace& document)
{
    m_document = document;
}

void DocumentReferenceCopier::setPart(const QString& sectionNumber, const QString& itemTitle)
{
    m_sectionNumber = sectionNumber;
    m_itemTitle     = itemTitle;
}

QString DocumentReferenceCopier::referenceText(const QString& headingNumber) const
{
    if (m_document.id.isEmpty()) {
        return QString();
    }

    // The heading under the pointer when there is one, the page's own number
    // otherwise: right-clicking in the middle of §4.3.2 cites that, and
    // right-clicking above the first heading cites §4.3.
    const QString number = headingNumber.isEmpty() ? m_sectionNumber : headingNumber;

    return DocumentReference::text(m_document.kind, m_document.name,
                                   m_document.documentNumber, number, m_itemTitle);
}

void DocumentReferenceCopier::addItemTo(QMenu* menu, const QString& headingNumber)
{
    const QString text = referenceText(headingNumber);
    if (menu == nullptr || text.isEmpty()) {
        return;
    }

    auto* action = new QAction(tr("Copy reference"), menu);
    action->setObjectName(QStringLiteral("copyReferenceAction"));
    // What will be copied, shown before it is: the reference is going into
    // somebody's email and they will want to see it first.
    action->setToolTip(text);
    connect(action, &QAction::triggered, this, [this, text] {
        QApplication::clipboard()->setText(text);
        showNotice(text);
        emit copied(text);
    });

    // At the top, above Qt's own Undo/Cut/Copy: in a controlled manual this
    // is the item being reached for, and the fixes round already settled
    // that the page's own items come before the editor's general ones (§3.4
    // of documents-editor-fixes-spec.md).
    QAction* first = menu->actions().value(0);
    if (first != nullptr) {
        menu->insertAction(first, action);
        menu->insertSeparator(first);
    } else {
        menu->addAction(action);
    }
}
