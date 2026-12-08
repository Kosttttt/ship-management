#pragma once

#include <QWidget>

class DocumentAttachmentPanel;
class DocumentPageOutline;

// **The right-hand column** (documents-editor-redesign-spec.md §1): "On this
// page" above, Attachments below, each folding to its own labelled strip.
//
// It exists because §1 moved attachments out of the page header and into this
// column, which then had two sections in it rather than one. The column is
// what the splitter holds and what folds away; the sections are what the
// reader opens and shuts. Keeping the two apart is what lets the outline
// arrive without touching how the attachments panel folds, and what gives
// `DocumentColumnLayout` one thing to ask about the column rather than two.
//
// The column counts as folded only when **both** sections are, which is the
// honest reading: a strip over an open attachments list is not a folded
// column, and treating it as one would have the layout narrow a column that
// still has a list in it.
class DocumentSideColumn : public QWidget
{
    Q_OBJECT

public:
    // Both panels are the screen's; this lays them out and reports on them.
    DocumentSideColumn(DocumentPageOutline* outline, DocumentAttachmentPanel* attachments,
                       QWidget* parent = nullptr);

    DocumentPageOutline*     outline() const { return m_outline; }
    DocumentAttachmentPanel* attachments() const { return m_attachments; }

    // §6 of the discoverability spec, for the column as a whole.
    bool isFolded() const;
    void setFoldedByUser(bool folded);

signals:
    void foldChanged(bool folded);

private:
    // Narrows the column to its strips when both sections are folded, and
    // lets it have the splitter's width again when either one opens.
    void sectionFoldChanged();

    DocumentPageOutline*     m_outline     = nullptr;
    DocumentAttachmentPanel* m_attachments = nullptr;
};
