#include "modules/documents/ui/DocumentLibraryTreeBuilder.h"

#include "modules/documents/data/DocumentRevisionStore.h"
#include "modules/documents/service/DocumentFilePublisher.h"
#include "modules/documents/service/DocumentPageStatus.h"
#include "modules/documents/ui/DocumentKindIcons.h"
#include "modules/documents/ui/DocumentTreeRow.h"

#include <QApplication>
#include <QFont>
#include <QPalette>
#include <QTreeWidget>

#include <optional>

namespace {

constexpr int kKindRole       = Qt::UserRole + 1;
constexpr int kIdRole         = Qt::UserRole + 2;
constexpr int kDocumentIdRole = Qt::UserRole + 3;

} // namespace

DocumentLibraryTreeBuilder::DocumentLibraryTreeBuilder(DocumentRevisionStore& revisions,
                                                       DocumentPageStatus&    status,
                                                       DocumentFilePublisher& filePublisher)
    : m_revisions(revisions)
    , m_status(status)
    , m_filePublisher(filePublisher)
{
}

void DocumentLibraryTreeBuilder::markAs(QTreeWidgetItem* item, DocumentLibraryNode::Kind kind,
                                        const QString& id, const QString& documentId)
{
    item->setData(0, kKindRole, static_cast<int>(kind));
    item->setData(0, kIdRole, id);
    item->setData(0, kDocumentIdRole, documentId);
}

DocumentLibraryNode DocumentLibraryTreeBuilder::nodeOf(const QTreeWidgetItem* item)
{
    DocumentLibraryNode node;
    if (item == nullptr) {
        return node;
    }
    node.kind       = static_cast<DocumentLibraryNode::Kind>(item->data(0, kKindRole).toInt());
    node.id         = item->data(0, kIdRole).toString();
    node.documentId = item->data(0, kDocumentIdRole).toString();
    return node;
}

QList<QTreeWidgetItem*> DocumentLibraryTreeBuilder::allItems(QTreeWidget* tree)
{
    return tree->findItems(QString(), Qt::MatchContains | Qt::MatchRecursive);
}

void DocumentLibraryTreeBuilder::addFolders(QTreeWidget* tree, const Contents& contents,
                                            QHash<QString, QTreeWidgetItem*>* items)
{
    // The list arrives ordered by position but not parents-before-children,
    // so a folder whose parent is not placed yet waits for the next pass. A
    // library is tens of folders at most, so repeating a short list a few
    // times is simpler and cheaper than building an index of children.
    QList<DocumentFolder> waiting = contents.folders;

    for (int pass = 0; pass < 100 && !waiting.isEmpty(); ++pass) {
        QList<DocumentFolder> stillWaiting;
        for (const DocumentFolder& folder : waiting) {
            QTreeWidgetItem* parent =
                folder.isAtTopLevel() ? nullptr : items->value(folder.parentId, nullptr);
            if (!folder.isAtTopLevel() && parent == nullptr) {
                stillWaiting.append(folder);
                continue;
            }

            auto* item =
                parent == nullptr ? new QTreeWidgetItem(tree) : new QTreeWidgetItem(parent);
            item->setText(0, folder.name);
            item->setIcon(0, DocumentKindIcons::folder());
            item->setToolTip(0, DocumentKindIcons::folderTooltip());
            markAs(item, DocumentLibraryNode::Kind::Folder, folder.id);
            items->insert(folder.id, item);
        }
        if (stillWaiting.size() == waiting.size()) {
            // Nothing placed this pass, so the rest have lost their parent —
            // shown at the top level rather than hidden, because an
            // unreachable folder is worse than a misplaced one.
            for (const DocumentFolder& folder : stillWaiting) {
                auto* item = new QTreeWidgetItem(tree);
                item->setText(0, folder.name);
                item->setIcon(0, DocumentKindIcons::folder());
                item->setToolTip(0, DocumentKindIcons::folderTooltip());
                markAs(item, DocumentLibraryNode::Kind::Folder, folder.id);
                items->insert(folder.id, item);
            }
            return;
        }
        waiting = stillWaiting;
    }
}

void DocumentLibraryTreeBuilder::addPages(QTreeWidgetItem* documentItem,
                                          const Contents&  contents,
                                          QHash<QString, QString>* pageTitles)
{
    QHash<QString, QTreeWidgetItem*> items;

    for (const DocumentPage& page : contents.pages) {
        const QString title = DocumentTreeRow::titleOf(page, m_revisions);
        pageTitles->insert(page.id, title);

        QTreeWidgetItem* parent = items.value(page.parentId, nullptr);
        auto*            item   = parent == nullptr ? new QTreeWidgetItem(documentItem)
                                                    : new QTreeWidgetItem(parent);
        markAs(item, DocumentLibraryNode::Kind::Page, page.id, contents.currentDocumentId);

        // Its text **or** its files, asked in the one place that answers it
        // (documents-layout-spec.md §1.3).
        bool changed = false;
        if (!m_status.hasUnpublishedChanges(page, &changed)) {
            m_errorString = m_status.errorString();
        }
        DocumentTreeRow::decorate(item, page, title, changed);

        items.insert(page.id, item);
    }
}

void DocumentLibraryTreeBuilder::addDocuments(
    QTreeWidget* tree, const Contents& contents,
    const QHash<QString, QTreeWidgetItem*>& folderItems, QHash<QString, QString>* pageTitles,
    QHash<QString, int>* documentRevisions)
{
    for (const DocumentSpace& document : contents.documents) {
        QTreeWidgetItem* parent = document.folderId.isEmpty()
                                      ? nullptr
                                      : folderItems.value(document.folderId, nullptr);

        auto* item =
            parent == nullptr ? new QTreeWidgetItem(tree) : new QTreeWidgetItem(parent);
        item->setText(0, document.name);
        markAs(item, DocumentLibraryNode::Kind::Document, document.id);

        // Which revision it is at. One query per document on each reload,
        // which a library of tens of documents can afford — and it is asked
        // once here for three readers: the icon's tooltip, the middle
        // column's contents list, and anything else that wants to say
        // "Rev 4" without asking again.
        // Absent when there is no revision at all. **Not 0**: Rev 0 is the
        // first revision of every document created from
        // document-control-register-spec.md §6 on, so a document at Rev 0 and
        // a document that has published nothing are two different things and
        // cannot share a number.
        std::optional<int>                   revision;
        std::optional<DocumentSpaceRevision> latest;
        if (!m_revisions.latestSpaceRevision(document.id, &latest)) {
            m_errorString = m_revisions.errorString();
        } else if (latest.has_value()) {
            revision = latest->number;
            documentRevisions->insert(document.id, *revision);
        }

        // documents-discoverability-spec.md §4: an icon and a tooltip
        // instead of the `[M]` `[C]` `[F]` prefixes, which were read before
        // the name and meant nothing until somebody explained them.
        item->setIcon(0, DocumentKindIcons::forKind(document.kind));
        item->setToolTip(0, DocumentKindIcons::tooltipFor(document.kind, revision));

        // A document is the thing that has revisions, so it reads as one.
        QFont font = item->font(0);
        font.setBold(true);
        item->setFont(0, font);

        // §3.5: "greyed in the tree with an 'Archived' mark". The mark is in
        // words rather than only a colour, because a grey row on its own
        // reads as "disabled" and says nothing about why.
        if (document.isArchived()) {
            item->setText(0, tr("%1  · Archived").arg(document.name));
            item->setForeground(0, QApplication::palette().brush(QPalette::Disabled,
                                                                 QPalette::WindowText));
            font.setBold(false);
            font.setItalic(true);
            item->setFont(0, font);
        }

        if (document.id == contents.currentDocumentId && document.hasPages()) {
            addPages(item, contents, pageTitles);
        }

        if (document.isFile()) {
            bool changed = false;
            if (!m_filePublisher.hasUnpublishedChanges(document.id, &changed)) {
                m_errorString = m_filePublisher.errorString();
            } else if (changed) {
                // The same marker a page with unpublished changes carries
                // (documents-layout-spec.md §1), for the same reason: a
                // version uploaded and not published is a change waiting.
                item->setText(0, item->text(0) + QStringLiteral("  ●"));
            }
        }
    }
}

void DocumentLibraryTreeBuilder::fill(QTreeWidget* tree, const Contents& contents,
                                      QHash<QString, QString>* pageTitles,
                                      QHash<QString, int>*     documentRevisions)
{
    m_errorString.clear();
    pageTitles->clear();
    documentRevisions->clear();
    tree->clear();

    QHash<QString, QTreeWidgetItem*> folderItems;
    addFolders(tree, contents, &folderItems);
    addDocuments(tree, contents, folderItems, pageTitles, documentRevisions);
    tree->expandAll();
}

QString DocumentLibraryTreeBuilder::errorString() const
{
    return m_errorString;
}

QString
DocumentLibraryTreeBuilder::Contents::nameOf(const DocumentLibraryNode&     node,
                                             const QHash<QString, QString>& pageTitles) const
{
    if (node.isFolder()) {
        for (const DocumentFolder& folder : folders) {
            if (folder.id == node.id) {
                return folder.name;
            }
        }
        return QString();
    }
    if (node.isDocument()) {
        for (const DocumentSpace& document : documents) {
            if (document.id == node.id) {
                return document.name;
            }
        }
        return QString();
    }
    return pageTitles.value(node.id);
}

DocumentSpace
DocumentLibraryTreeBuilder::Contents::documentOf(const DocumentLibraryNode& node) const
{
    const QString wanted = node.isPage() ? node.documentId
                                         : (node.isDocument() ? node.id : QString());
    for (const DocumentSpace& document : documents) {
        if (document.id == wanted) {
            return document;
        }
    }
    return DocumentSpace();
}

void DocumentLibraryTreeBuilder::restoreSelection(QTreeWidget*               tree,
                                                  const DocumentLibraryNode& previous)
{
    const QList<QTreeWidgetItem*> all     = allItems(tree);
    QTreeWidgetItem*              restore = nullptr;
    for (QTreeWidgetItem* item : all) {
        const DocumentLibraryNode node = nodeOf(item);
        if (node.kind == previous.kind && node.id == previous.id) {
            restore = item;
            break;
        }
    }
    if (restore == nullptr && !all.isEmpty()) {
        restore = all.first();
    }
    if (restore != nullptr) {
        tree->setCurrentItem(restore);
    }
}
