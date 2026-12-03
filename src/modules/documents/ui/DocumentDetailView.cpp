#include "modules/documents/ui/DocumentDetailView.h"

#include "modules/documents/ui/DocumentFileView.h"
#include "modules/documents/ui/DocumentPageView.h"

#include <QLabel>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace {

constexpr int kPagePage   = 0;
constexpr int kFilePage   = 1;
constexpr int kFolderPage = 2;

// "3 folders and 2 documents", spelled out rather than through %n: there is
// no translation file in this project yet, and %n renders as "(s)" without
// one — which was a complaint about an earlier screen.
QString contentsLine(int folders, int documents)
{
    const QString folderPart = folders == 1 ? DocumentDetailView::tr("1 folder")
                                            : DocumentDetailView::tr("%1 folders").arg(folders);
    const QString documentPart =
        documents == 1 ? DocumentDetailView::tr("1 document")
                       : DocumentDetailView::tr("%1 documents").arg(documents);
    return DocumentDetailView::tr("%1 and %2").arg(folderPart, documentPart);
}

} // namespace

DocumentDetailView::DocumentDetailView(DocumentImageStore& images, QWidget* parent)
    : QWidget(parent)
{
    m_pageView = new DocumentPageView(images, this);
    m_fileView = new DocumentFileView(this);

    m_folder = new QLabel(QString(), this);
    m_folder->setObjectName(QStringLiteral("documentFolderView"));
    m_folder->setWordWrap(true);
    m_folder->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_folder->setMargin(12);

    m_stack = new QStackedWidget(this);
    m_stack->setObjectName(QStringLiteral("documentDetailStack"));
    m_stack->insertWidget(kPagePage, m_pageView);
    m_stack->insertWidget(kFilePage, m_fileView);
    m_stack->insertWidget(kFolderPage, m_folder);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_stack, 1);
}

void DocumentDetailView::showPage(const DocumentPageState& state, const DocumentSpace& document,
                                  const QStringList& trail, bool editable)
{
    m_pageView->showPage(state, document, trail, editable);
    m_stack->setCurrentIndex(kPagePage);
}

void DocumentDetailView::showFile(const DocumentSpace&     document,
                                  const DocumentFileState& state, const QStringList& trail,
                                  bool editable)
{
    m_fileView->showFor(document, state, trail, editable);
    m_stack->setCurrentIndex(kFilePage);
}

void DocumentDetailView::showFolder(const QStringList& trail, int folders, int documents)
{
    const QString name = trail.isEmpty() ? QString() : trail.last();
    m_folder->setText(tr("<h2>%1</h2><p>%2</p>")
                          .arg(name.toHtmlEscaped(), contentsLine(folders, documents)));
    m_stack->setCurrentIndex(kFolderPage);
}

void DocumentDetailView::showNothing(const QString& message)
{
    // Through the page view, which already knows how to say "nothing is
    // selected" — a fourth stack page saying the same thing in different
    // words would only be a way for the two to drift apart.
    m_pageView->showNothing(message);
    m_stack->setCurrentIndex(kPagePage);
}
