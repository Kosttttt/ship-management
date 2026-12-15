#pragma once

#include "modules/documents/domain/DocumentFileVersion.h"
#include "modules/documents/domain/DocumentPage.h"
#include "modules/documents/domain/DocumentSpace.h"
#include "modules/documents/ui/DocumentOverviewView.h"

#include <QList>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <optional>

class DocumentFileView;
class DocumentRegisterView;
class DocumentImageStore;
class DocumentPageView;
class DocumentRichEdit;
class QStackedWidget;

// The **middle column** of the Documents screen: whatever is selected in the
// library tree (document-library-spec.md §5) — a page, a File document, or,
// through DocumentOverviewView, a folder, a document's table of contents or
// an empty library (documents-discoverability-spec.md §5).
//
// A stack rather than one widget with branches, so there is never a moment
// when a page and a file are both on screen, and so none of the three views
// has to know the others exist.
//
// It is only the switch. What a page looks like is DocumentPageView's, a File
// document DocumentFileView's, and anything that is not one page
// DocumentOverviewView's — and what any of their buttons does is the
// screen's, which is why all three are reachable from here.
class DocumentDetailView : public QWidget
{
    Q_OBJECT

public:
    explicit DocumentDetailView(DocumentImageStore& images, QWidget* parent = nullptr);

    // `revisionLine` is §3.2's `Rev 3 · Content · effective 15 Mar 2027`,
    // composed once by DocumentRevisionLines and empty when the page has
    // never been published.
    void showPage(const DocumentPageState& state, const DocumentSpace& document,
                  const QString& revisionLine, const QStringList& trail, bool editable,
                  const QString& numberPrefix = QString(),
                  const QString& publishLabel = QString());
    void showFile(const DocumentSpace& document, const DocumentFileState& state,
                  const QString& revisionLine, const QStringList& trail, bool editable);

    // §5: a folder shows what is in it and the next step, not two counts.
    void showFolder(const QStringList& trail, const QList<DocumentOverviewEntry>& contents,
                    bool editable);

    // §5: a Manual or Collection selected shows its table of contents — and
    // says it has none **only when it has none**, which is §1's bug.
    void showDocument(const QStringList& trail, const DocumentSpace& document,
                      const QString& revisionLine, const QString& reviewLine,
                      ReviewUrgency urgency,
                      const QList<DocumentOverviewEntry>& sections, bool editable);

    void showEmptyLibrary(bool editable);
    void showNothing(const QString& message);

    // document-control-register-spec.md §3.7: the Register button "replaces
    // the middle column". A fourth page of the same stack rather than a
    // window of its own, so the register is always the library the tree is
    // pointing at and the two cannot drift apart.
    void showRegister();

    // §3 of documents-polish-before-import-spec.md: reading mode, passed
    // on to the page view, which owns the toolbars and the text. The other
    // views — the overview, a File document, the register — have no reading
    // mode of their own and are left alone.
    void setReadingMode(bool on);

signals:
    // **What the outline should be following** — the page view's own signal
    // when a page is on screen, and nothing at all whenever the middle
    // column shows something that is not a page
    // (documents-editor-fixes-spec.md §2.7).
    //
    // It is emitted from here rather than from the page view because only
    // this class knows that the stack has moved on. While the page view was
    // the only source, selecting a document left "On this page (1) 1.1
    // Responsibilities" standing over that document's overview.
    // The outline panel follows this editor, numbering its headings from
    // this page number. `kind` is the document the reader is in, so the
    // panel can use its own word for a child of it — Unset where there is
    // no document at all (§3.2).
    void outlineSourceChanged(DocumentRichEdit* editor, const QString& pageNumber,
                              SpaceKind kind);

public:
    DocumentPageView*     pageView() const { return m_pageView; }
    DocumentFileView*     fileView() const { return m_fileView; }
    DocumentOverviewView* overview() const { return m_overview; }
    DocumentRegisterView* registerView() const { return m_register; }

private:
    QStackedWidget*       m_stack    = nullptr;
    DocumentPageView*     m_pageView = nullptr;
    DocumentFileView*     m_fileView = nullptr;
    DocumentOverviewView* m_overview = nullptr;
    DocumentRegisterView* m_register = nullptr;
};
