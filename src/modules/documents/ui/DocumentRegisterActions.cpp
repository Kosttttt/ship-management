#include "modules/documents/ui/DocumentRegisterActions.h"

#include "core/CsvFile.h"
#include "modules/documents/data/DocumentRegisterReader.h"
#include "modules/documents/ui/DocumentRegisterModel.h"
#include "modules/documents/ui/DocumentRegisterView.h"

#include <QAbstractItemModel>
#include <QDate>
#include <QFileDialog>
#include <QList>
#include <QMessageBox>
#include <QStringList>

DocumentRegisterActions::DocumentRegisterActions(DocumentRegisterReader& reader,
                                                 DocumentRegisterView*   view,
                                                 QObject*                parent)
    : QObject(parent)
    , m_reader(reader)
    , m_view(view)
{
}

void DocumentRegisterActions::refresh(const QString& vesselId, const QString& libraryName,
                                      bool includeArchived)
{
    QList<DocumentRegisterReader::Row> rows;

    // Today's date, read at the moment of display, which is what decides
    // every status and every review colour in the table (CLAUDE.md §6
    // rule 7).
    if (!m_reader.rows(vesselId, includeArchived, QDate::currentDate(), &rows)) {
        QMessageBox::warning(m_view, tr("Could not read the register"),
                             m_reader.errorString());
        return;
    }

    m_view->model()->setRows(rows);
    m_view->refresh(libraryName);
}

void DocumentRegisterActions::exportCsv()
{
    const QAbstractItemModel* shown = m_view->shownModel();
    if (shown->rowCount() == 0) {
        QMessageBox::information(m_view, tr("Nothing to export"),
                                 tr("There are no documents in this register."));
        return;
    }

    const QString filePath = QFileDialog::getSaveFileName(
        m_view, tr("Export the register"), QStringLiteral("document-register.csv"),
        tr("CSV files (*.csv)"));
    if (filePath.isEmpty()) {
        return;
    }

    const QList<QStringList> table = csvTableOf(shown);

    QString error;
    if (!CsvFile::write(filePath, table, &error)) {
        QMessageBox::warning(m_view, tr("Could not write the file"), error);
        return;
    }

    QMessageBox::information(
        m_view, tr("Register exported"),
        tr("%1 documents were written to the file.").arg(shown->rowCount()));
}

QList<QStringList> DocumentRegisterActions::csvTableOf(const QAbstractItemModel* shown)
{
    QList<QStringList> table;

    QStringList heading;
    for (int column = 0; column < DocumentRegisterModel::ColumnCount; ++column) {
        heading.append(DocumentRegisterModel::headingFor(column));
    }
    table.append(heading);

    // Read through the model the table is showing, so the rows come out in
    // the order and the selection on screen.
    for (int row = 0; row < shown->rowCount(); ++row) {
        QStringList line;
        for (int column = 0; column < DocumentRegisterModel::ColumnCount; ++column) {
            line.append(shown->index(row, column).data(Qt::DisplayRole).toString());
        }
        table.append(line);
    }
    return table;
}
