#pragma once

#include <QString>
#include <QWidget>

class DocumentEditorToolbar;
class DocumentImageStore;
class DocumentRichEdit;
class QLineEdit;

// The editing side of a page: its title, the rich-text editor with its
// toolbar, and Save / Cancel (document-management-spec.md §5, §6.1).
//
// Split from DocumentPageView for size (CLAUDE.md §9) once
// documents-layout-spec.md §2.3 added two more buttons to that view's
// toolbar. The seam is the one the view already had inside it: page 0 of its
// stack reads, page 1 edits, and this is page 1.
//
// It decides nothing. It is handed a title and some content, it reports that
// Save was pressed, and what either means is the screen's business.
class DocumentPageEditor : public QWidget
{
    Q_OBJECT

public:
    DocumentPageEditor(DocumentImageStore& images, QWidget* parent = nullptr);

    // Opens on this title and content, and puts the cursor in the text.
    void startFrom(const QString& title, const QString& content);

    QString title() const;
    QString content() const;

signals:
    void saveRequested();
    void cancelled();

private:
    DocumentRichEdit*      m_editor    = nullptr;
    DocumentEditorToolbar* m_toolbar   = nullptr;
    QLineEdit*             m_titleEdit = nullptr;
};
