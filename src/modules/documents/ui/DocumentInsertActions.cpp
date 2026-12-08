#include "modules/documents/ui/DocumentInsertActions.h"

#include "modules/documents/ui/DocumentRichEdit.h"
#include "widgets/IconToolbar.h"
#include "widgets/TableGridPicker.h"

#include <QCursor>
#include <QFileDialog>
#include <QImage>
#include <QImageReader>
#include <QInputDialog>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QObject>
#include <QTextCursor>
#include <QTextTable>
#include <QWidgetAction>

DocumentInsertActions::DocumentInsertActions(DocumentRichEdit* editor, IconToolbar* bar)
    : m_editor(editor)
    , m_bar(bar)
{
}

void DocumentInsertActions::insertTable()
{
    // §3's grid picker, in a menu under the button — two numbers typed into
    // two dialogs was the old way, and the developer's "not intuitive".
    QMenu menu(m_bar);
    auto* picker = new TableGridPicker(8, 8, &menu);

    auto* holder = new QWidgetAction(&menu);
    holder->setDefaultWidget(picker);
    menu.addAction(holder);

    int rows    = 0;
    int columns = 0;
    QObject::connect(picker, &TableGridPicker::chosen, &menu,
                     [&rows, &columns, &menu](int r, int c) {
                         rows    = r;
                         columns = c;
                         menu.close();
                     });

    // Under the button that was pressed, which is where a menu belongs.
    QWidget* button = m_bar->findChild<QWidget*>(QStringLiteral("insertTableActionButton"));
    menu.exec(button != nullptr ? button->mapToGlobal(QPoint(0, button->height()))
                                : QCursor::pos());

    if (rows <= 0 || columns <= 0) {
        return;
    }

    QTextTableFormat format;
    format.setCellPadding(4);
    format.setCellSpacing(0);
    // A visible grid: a table in a procedure is usually a table of values,
    // and one without lines reads as a jumble of words.
    format.setBorder(1);
    format.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
    // A header row by default, because nearly every table in a manual has
    // one, and DocumentTableTools can turn it off.
    format.setHeaderRowCount(1);

    QTextTable* made = m_editor->textCursor().insertTable(rows, columns, format);

    // In the first cell, ready to type, and the table bar appears with it.
    m_editor->setTextCursor(made->cellAt(0, 0).firstCursorPosition());
    m_editor->setFocus();
}

void DocumentInsertActions::insertPicture()
{
    // The formats this Qt build can actually read, asked rather than listed:
    // a filter naming something unsupported is a file the user can choose
    // and then be told off for.
    QStringList patterns;
    for (const QByteArray& format : QImageReader::supportedImageFormats()) {
        patterns.append(QStringLiteral("*.%1").arg(QString::fromLatin1(format)));
    }

    const QString chosen = QFileDialog::getOpenFileName(
        m_bar, QObject::tr("Insert picture"), QString(),
        QObject::tr("Pictures (%1)").arg(patterns.join(QLatin1Char(' '))));
    if (chosen.isEmpty()) {
        return;
    }

    const QImage image(chosen);
    QString      error;
    if (!m_editor->insertStoredImage(image, &error)) {
        QMessageBox::warning(
            m_bar, QObject::tr("Could not insert the picture"),
            error.isEmpty() ? QObject::tr("That file could not be read as a picture.") : error);
    }
}

void DocumentInsertActions::insertLink()
{
    // §3: "Link (to a web address; links between pages come later)."
    QTextCursor   cursor = m_editor->textCursor();
    const QString shown  = cursor.selectedText();

    bool          accepted = false;
    const QString address  = QInputDialog::getText(
        m_bar, QObject::tr("Insert link"), QObject::tr("Web address:"), QLineEdit::Normal,
        QStringLiteral("https://"), &accepted);
    if (!accepted || address.isEmpty() || address == QStringLiteral("https://")) {
        return;
    }

    QTextCharFormat format;
    format.setAnchor(true);
    format.setAnchorHref(address);
    format.setForeground(QColor(38, 110, 190));
    format.setFontUnderline(true);

    // Selected text keeps its words and becomes the link; with nothing
    // selected the address is its own text, which is what a reader expects
    // from pasting a URL.
    cursor.insertText(shown.isEmpty() ? address : shown, format);
}
