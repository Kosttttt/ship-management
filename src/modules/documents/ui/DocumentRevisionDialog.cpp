#include "modules/documents/ui/DocumentRevisionDialog.h"

#include "core/HouseDate.h"

#include "modules/documents/domain/DocumentDiff.h"
#include "modules/documents/ui/DocumentDiffRenderer.h"
#include "modules/documents/ui/DocumentRichEdit.h"

#include "modules/documents/ui/DocumentWidgetState.h"

#include <QDialogButtonBox>
#include <QFont>
#include <QLabel>
#include <QVBoxLayout>

DocumentRevisionDialog::DocumentRevisionDialog(const QString&      heading,
                                               DocumentImageStore& images, QWidget* parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("documentRevisionDialog"));
    setModal(true);
    DocumentWidgetState::rememberSize(this, QStringLiteral("revision")); // §2.4

    m_heading = new QLabel(heading, this);
    m_heading->setObjectName(QStringLiteral("revisionHeading"));
    m_heading->setWordWrap(true);
    QFont headingFont = m_heading->font();
    headingFont.setBold(true);
    m_heading->setFont(headingFont);

    m_legend = new QLabel(QString(), this);
    m_legend->setObjectName(QStringLiteral("revisionLegend"));
    m_legend->setWordWrap(true);
    m_legend->setVisible(false);

    // §3.4: the red bar. Hidden unless there is something to warn about, so
    // the current revision opens with nothing shouting at the reader.
    m_superseded = new QLabel(QString(), this);
    m_superseded->setObjectName(QStringLiteral("revisionSupersededBar"));
    m_superseded->setWordWrap(true);
    m_superseded->setVisible(false);
    m_superseded->setStyleSheet(QStringLiteral(
        "QLabel { background: #C0392B; color: white; padding: 6px; font-weight: bold; }"));

    // The same widget the page itself is read in, so a revision's pictures,
    // tables and lists look exactly as they did when it was in force.
    m_page = new DocumentRichEdit(images, this);
    m_page->setObjectName(QStringLiteral("revisionPage"));
    m_page->setReadOnly(true);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_superseded);
    layout->addWidget(m_heading);
    layout->addWidget(m_legend);
    layout->addWidget(m_page, 1);
    layout->addWidget(buttons);
}

DocumentRevisionDialog* DocumentRevisionDialog::view(const QString& heading, const QString& title,
                                                     const QString&      content,
                                                     DocumentImageStore& images,
                                                     QWidget*       parent,
                                                     const QString& supersededBanner)
{
    auto* dialog = new DocumentRevisionDialog(heading, images, parent);
    dialog->setWindowTitle(title);
    dialog->m_page->setHtml(content);

    // §3.4: at the top, above the heading, because it is the first thing
    // that has to be read.
    dialog->m_superseded->setText(supersededBanner);
    dialog->m_superseded->setVisible(!supersededBanner.isEmpty());
    return dialog;
}

QString DocumentRevisionDialog::attachmentLine(
    const QList<DocumentAttachmentSets::Change>& changes)
{
    QStringList parts;
    for (const DocumentAttachmentSets::Change& change : changes) {
        if (change.fromSequence == 0) {
            parts.append(tr("%1 added").arg(change.name));
        } else if (change.toSequence == 0) {
            parts.append(tr("%1 removed").arg(change.name));
        } else {
            parts.append(tr("%1 v%2 → v%3")
                             .arg(change.name)
                             .arg(change.fromSequence)
                             .arg(change.toSequence));
        }
    }
    // §1.2's separator, which reads as one line rather than a list.
    return parts.join(QStringLiteral(" · "));
}

DocumentRevisionDialog* DocumentRevisionDialog::compare(const QString& legend,
                                                        const QString& title,
                                                        const QString& oldContent,
                                                        const QString& newContent,
                                                        DocumentImageStore& images,
                                                        QWidget*            parent,
                                                        const QString&      attachmentLine)
{
    auto* dialog = new DocumentRevisionDialog(title, images, parent);
    dialog->setWindowTitle(tr("Compare"));

    // The files under the words, because a form is part of the revision
    // (§1.2 of document-attachments-search-spec.md).
    dialog->m_legend->setText(attachmentLine.isEmpty()
                                  ? legend
                                  : legend + QLatin1Char('\n') + attachmentLine);
    dialog->m_legend->setVisible(true);

    // The newer version is the page; the marks go on top of it (§4.2).
    dialog->m_page->setHtml(newContent);

    const DocumentDiff::Result result = DocumentDiff::compare(oldContent, newContent);
    DocumentDiffRenderer::apply(dialog->m_page->document(), result);

    if (result.isUnchanged() && attachmentLine.isEmpty()) {
        // Said plainly rather than shown as a page with no marks on it,
        // which looks the same as a comparison that failed.
        //
        // Only when there is nothing on the files line either: a page whose
        // words are the same and whose form went from v1 to v2 **has**
        // changed, and saying "nothing has changed" over the top of that
        // line was the rest of what the developer saw
        // (documents-layout-spec.md §1).
        dialog->m_legend->setText(legend + QStringLiteral("\n")
                                  + tr("Nothing has changed between these two."));
    }

    // Painting the marks is an edit as far as the widget is concerned, so
    // the undo history is cleared: there is nothing here a reader may undo.
    dialog->m_page->document()->clearUndoRedoStacks();
    return dialog;
}

namespace {

QString shownDate(const QDateTime& utc)
{
    // Stored UTC, shown local (CLAUDE.md §6.2).
    return HouseDate::text(utc.toLocalTime().date());
}

} // namespace

DocumentRevisionDialog* DocumentRevisionDialog::compareRevisions(
    const DocumentPageRevision& older, const DocumentPageRevision& newer,
    DocumentImageStore& images, QWidget* parent,
    const QList<DocumentAttachmentSets::Change>& attachmentChanges)
{
    return compare(tr("Comparing Rev %1 (%2) → Rev %3 (%4)")
                       .arg(older.number)
                       .arg(shownDate(older.publishedAtUtc))
                       .arg(newer.number)
                       .arg(shownDate(newer.publishedAtUtc)),
                   newer.title, older.content, newer.content, images, parent,
                   attachmentLine(attachmentChanges));
}

DocumentRevisionDialog* DocumentRevisionDialog::compareWithDraft(
    const DocumentPageRevision& published, const QString& draftTitle,
    const QString& draftContent, DocumentImageStore& images, QWidget* parent,
    const QList<DocumentAttachmentSets::Change>& attachmentChanges, bool textUnchanged)
{
    // §1.3 of documents-layout-spec.md: a page whose only change is a file
    // is compared against itself, so the legend has to say why there are no
    // marks on it — "Text unchanged · SM 73.docx v1 → v2".
    QString files = attachmentLine(attachmentChanges);
    if (textUnchanged) {
        files = files.isEmpty()
                    ? tr("Text unchanged")
                    : tr("Text unchanged") + QStringLiteral(" · ") + files;
    }

    return compare(tr("Comparing Rev %1 (%2) → this draft")
                       .arg(published.number)
                       .arg(shownDate(published.publishedAtUtc)),
                   draftTitle.isEmpty() ? published.title : draftTitle, published.content,
                   draftContent, images, parent, files);
}
