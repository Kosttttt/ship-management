#pragma once

#include "modules/documents/domain/DocumentFileVersion.h"
#include "modules/documents/domain/DocumentPage.h"
#include "modules/documents/domain/DocumentSpace.h"

#include <QString>
#include <QStringList>
#include <QWidget>

class DocumentFileView;
class DocumentImageStore;
class DocumentPageView;
class QLabel;
class QStackedWidget;

// The **middle column** of the Documents screen: whatever is selected in the
// library tree (document-library-spec.md §5) — a page, a File document, or a
// folder, which shows just its name and what is in it.
//
// A stack of three rather than one widget with branches, so there is never a
// moment when a page and a file are both on screen, and so neither of the two
// views has to know the other exists.
//
// It is only the switch. What a page looks like is DocumentPageView's, what a
// File document looks like is DocumentFileView's, and what either of their
// buttons does is the screen's — which is why both are reachable from here.
class DocumentDetailView : public QWidget
{
    Q_OBJECT

public:
    explicit DocumentDetailView(DocumentImageStore& images, QWidget* parent = nullptr);

    void showPage(const DocumentPageState& state, const DocumentSpace& document,
                  const QStringList& trail, bool editable);
    void showFile(const DocumentSpace& document, const DocumentFileState& state,
                  const QStringList& trail, bool editable);

    // A folder: its name and what is in it. Counts rather than a second tree,
    // because the tree on the left is already showing them.
    void showFolder(const QStringList& trail, int folders, int documents);

    void showNothing(const QString& message);

    DocumentPageView* pageView() const { return m_pageView; }
    DocumentFileView* fileView() const { return m_fileView; }

private:
    QStackedWidget*   m_stack    = nullptr;
    DocumentPageView* m_pageView = nullptr;
    DocumentFileView* m_fileView = nullptr;
    QLabel*           m_folder   = nullptr;
};
