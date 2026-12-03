#include "modules/documents/ui/DocumentAttachmentRow.h"

#include <QCoreApplication>
#include <QFont>
#include <QHeaderView>
#include <QTableWidget>

namespace {

enum Column {
    NameColumn,
    VersionColumn,
    SizeColumn,
    DateColumn,
    ChangeColumn,
    DescriptionColumn,
    ColumnCount,
};

QString translated(const char* text)
{
    return QCoreApplication::translate("DocumentAttachmentRow", text);
}

// §1.2's marks, in the words the list shows them in.
QString changeLabel(const DocumentAttachment& attachment)
{
    switch (attachment.change()) {
    case DocumentAttachment::Change::Added:
        return translated("new");
    case DocumentAttachment::Change::NewVersion:
        return translated("new version");
    case DocumentAttachment::Change::Removed:
        return translated("to be removed");
    case DocumentAttachment::Change::None:
        break;
    }
    return QString();
}

} // namespace

QStringList DocumentAttachmentRow::headings()
{
    return {translated("Name"),   translated("Version"), translated("Size"),
            translated("Date"),   translated("Change"),  translated("Description")};
}

int DocumentAttachmentRow::columnCount()
{
    return ColumnCount;
}

QString DocumentAttachmentRow::idOfRow(const QTableWidget* table, int row)
{
    QTableWidgetItem* name = table->item(row, NameColumn);
    return name == nullptr ? QString() : name->data(Qt::UserRole).toString();
}

void DocumentAttachmentRow::fill(QTableWidget* table, const QList<DocumentAttachment>& attachments,
                                 const QString& keepSelected)
{
    table->setRowCount(attachments.size());
    for (int row = 0; row < attachments.size(); ++row) {
        const DocumentAttachment& attachment = attachments.at(row);

        auto* name = new QTableWidgetItem(attachment.name);
        name->setData(Qt::UserRole, attachment.id);

        auto* version = new QTableWidgetItem(
            attachment.latest.sequence > 0
                ? translated("v%1").arg(attachment.latest.sequence)
                : QString());
        auto* size = new QTableWidgetItem(
            DocumentAttachmentLimits::formatSize(attachment.latest.sizeBytes));
        auto* date = new QTableWidgetItem(
            attachment.latest.createdAtUtc.toLocalTime().toString(
                QStringLiteral("dd MMM yyyy"))); // stored UTC, shown local
        auto* change      = new QTableWidgetItem(changeLabel(attachment));
        auto* description = new QTableWidgetItem(attachment.description);

        if (attachment.change() == DocumentAttachment::Change::Removed) {
            // Struck through while it is on its way out, the same marking a
            // page withdrawn from a manual gets (§1.2).
            QFont marked = name->font();
            marked.setStrikeOut(true);
            name->setFont(marked);
            description->setFont(marked);
        }

        table->setItem(row, NameColumn, name);
        table->setItem(row, VersionColumn, version);
        table->setItem(row, SizeColumn, size);
        table->setItem(row, DateColumn, date);
        table->setItem(row, ChangeColumn, change);
        table->setItem(row, DescriptionColumn, description);

        if (attachment.id == keepSelected) {
            table->selectRow(row);
        }
    }

    table->horizontalHeader()->setStretchLastSection(true);
    table->resizeColumnToContents(NameColumn);
}
