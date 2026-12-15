#include "modules/documents/ui/DocumentDetailView.h"

#include "modules/documents/ui/DocumentFileView.h"
#include "modules/documents/ui/DocumentPageView.h"
#include "modules/documents/ui/DocumentRegisterView.h"

#include <QStackedWidget>
#include <QVBoxLayout>

namespace {

constexpr int kPagePage     = 0;
constexpr int kFilePage     = 1;
constexpr int kOverviewPage = 2;
constexpr int kRegisterPage = 3;

} // namespace

DocumentDetailView::DocumentDetailView(DocumentImageStore& images, QWidget* parent)
    : QWidget(parent)
{
    m_pageView = new DocumentPageView(images, this);
    m_fileView = new DocumentFileView(this);
    m_overview = new DocumentOverviewView(this);
    m_register = new DocumentRegisterView(this);

    m_stack = new QStackedWidget(this);
    m_stack->setObjectName(QStringLiteral("documentDetailStack"));
    m_stack->insertWidget(kPagePage, m_pageView);
    m_stack->insertWidget(kFilePage, m_fileView);
    m_stack->insertWidget(kOverviewPage, m_overview);
    m_stack->insertWidget(kRegisterPage, m_register);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_stack, 1);

    // §2.7: while a page is on screen the page view decides what the outline
    // follows, because it is the one place that knows which of its two views
    // the page landed in. Every other show*() below says "no page" for
    // itself, next to the line that switches the stack.
    connect(m_pageView, &DocumentPageView::outlineSourceChanged, this,
            &DocumentDetailView::outlineSourceChanged);
}

void DocumentDetailView::showPage(const DocumentPageState& state,
                                  const DocumentSpace& document, const QString& revisionLine,
                                  const QStringList& trail, bool editable,
                                  const QString& numberPrefix, const QString& publishLabel)
{
    m_pageView->showPage(state, document, revisionLine, trail, editable, numberPrefix,
                         publishLabel);
    m_stack->setCurrentIndex(kPagePage);
}

void DocumentDetailView::showFile(const DocumentSpace&     document,
                                  const DocumentFileState& state,
                                  const QString& revisionLine, const QStringList& trail,
                                  bool editable)
{
    m_fileView->showFor(document, state, revisionLine, trail, editable);
    m_stack->setCurrentIndex(kFilePage);
    emit outlineSourceChanged(nullptr, QString(), SpaceKind::Unset);
}

void DocumentDetailView::showFolder(const QStringList&                  trail,
                                    const QList<DocumentOverviewEntry>& contents, bool editable)
{
    m_overview->setEditable(editable);
    m_overview->showFolder(trail, contents);
    m_stack->setCurrentIndex(kOverviewPage);
    emit outlineSourceChanged(nullptr, QString(), SpaceKind::Unset);
}

void DocumentDetailView::showDocument(const QStringList&   trail,
                                      const DocumentSpace& document,
                                      const QString& revisionLine,
                                      const QString& reviewLine, ReviewUrgency urgency,
                                      const QList<DocumentOverviewEntry>& sections,
                                      bool                                editable)
{
    m_overview->setEditable(editable);
    m_overview->showDocument(trail, document, revisionLine, reviewLine, urgency, sections);
    m_stack->setCurrentIndex(kOverviewPage);

    // Nothing is open, but the reader is looking at a Manual or a
    // Collection, so the panel can invite them in that document's own
    // word: "Select a section" or "Select a page" (§3.2). Everywhere
    // else above there is no document, and the word with it.
    emit outlineSourceChanged(nullptr, QString(), document.kind);
}

void DocumentDetailView::showEmptyLibrary(bool editable)
{
    m_overview->setEditable(editable);
    m_overview->showEmptyLibrary();
    m_stack->setCurrentIndex(kOverviewPage);
    emit outlineSourceChanged(nullptr, QString(), SpaceKind::Unset);
}

void DocumentDetailView::showNothing(const QString& message)
{
    // Through the overview rather than the page view: "nothing is selected"
    // belongs with "this folder is empty" and "this library is empty", and
    // one widget saying all three cannot drift apart from itself.
    m_overview->setEditable(false);
    m_overview->showMessage(message);
    m_stack->setCurrentIndex(kOverviewPage);
    emit outlineSourceChanged(nullptr, QString(), SpaceKind::Unset);
}

void DocumentDetailView::setReadingMode(bool on)
{
    m_pageView->setReadingMode(on);
}

void DocumentDetailView::showRegister()
{
    m_stack->setCurrentIndex(kRegisterPage);
    emit outlineSourceChanged(nullptr, QString(), SpaceKind::Unset);
}
