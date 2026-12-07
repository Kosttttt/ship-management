#pragma once

#include <QString>
#include <QWidget>

class DocumentEditorToolbar;
class DocumentImageStore;
class DocumentRichEdit;
class QLineEdit;

// The editing side of a page: its title and the rich-text editor with its
// toolbar (document-management-spec.md §5, §6.1).
//
// Split from DocumentPageView for size (CLAUDE.md §9) once
// documents-layout-spec.md §2.3 added two more buttons to that view's
// toolbar. The seam is the one the view already had inside it: page 0 of its
// stack reads, page 1 edits, and this is page 1.
//
// **No Save / Cancel row of its own any more** (step4-followups-spec.md §4).
// It had one at the bottom, and the developer found the two buttons below the
// bottom of the screen with the window maximised — §2 explains why the window
// was too tall, but a row that can fall off the bottom at all is the wrong
// place for the only way to keep your work. Save and Cancel now sit in the
// header row above the page, where Edit was, Confluence-style. The editor
// keeps the keyboard half of it: **Ctrl+S saves, Esc cancels**.
//
// It decides nothing. It is handed a title and some content, it reports that
// Save was pressed, and what either means is the screen's business — the
// "discard what you typed?" question included.
class DocumentPageEditor : public QWidget
{
    Q_OBJECT

public:
    DocumentPageEditor(DocumentImageStore& images, QWidget* parent = nullptr);

    // Opens on this title and content, and puts the cursor in the text.
    void startFrom(const QString& title, const QString& content);

    // §5: a brand-new section opens with its **title selected**, ready to
    // type over, because the first thing anybody does with "1 General" is
    // name it something else.
    void selectTitle();

    QString title() const;
    QString content() const;

    // Whether anything has been typed since startFrom(). What Esc and Cancel
    // ask before throwing the edit away (§4) — compared against what the
    // editor opened on rather than tracked with a flag, so an edit that was
    // typed and then undone back to where it started counts as no change.
    bool hasUnsavedEdits() const;

signals:
    void saveRequested();
    void cancelled();

protected:
    // Ctrl+S and Esc (§4).
    //
    // Handled here as well as by the header buttons' own shortcuts, because
    // the two reach it by different routes: a button shortcut needs the
    // window to be active, while a key pressed inside the editor arrives
    // here by ordinary propagation — the rich-text editor handles neither
    // key, so it passes both up to its parent. One of the two always works,
    // including in a test with no window on screen.
    void keyPressEvent(QKeyEvent* event) override;

private:
    DocumentRichEdit*      m_editor    = nullptr;
    DocumentEditorToolbar* m_toolbar   = nullptr;
    QLineEdit*             m_titleEdit = nullptr;

    // What startFrom() opened on, for hasUnsavedEdits(). Compared as the
    // editor itself reports them.
    QString m_openedTitle;
    QString m_openedContent;
};
