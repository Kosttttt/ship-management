#include "DocumentPictureActions.h"

#include "DocumentPictureTools.h"
#include "DocumentRichEdit.h"

#include <QAction>
#include <QFileDialog>
#include <QImage>
#include <QImageReader>
#include <QMenu>
#include <QMessageBox>
#include <QTextBlockFormat>
#include <QTextCursor>
#include <QTextDocument>

DocumentPictureActions::DocumentPictureActions(DocumentPictureTools& tools,
                                               DocumentRichEdit*     editor)
    : QObject(editor)
    , m_tools(tools)
    , m_editor(editor)
{
}

void DocumentPictureActions::setWidthPercent(int percent)
{
    const QSizeF natural = m_tools.naturalSize();
    if (natural.width() <= 0) {
        return;
    }

    // "The page width" is the width the text is laid out in, which is what
    // the writer sees as the page. Asked of the document rather than the
    // widget, so a window that is wider than the page does not make 100 %
    // mean wider than the page.
    qreal pageWidth = m_editor->document()->textWidth();
    if (pageWidth <= 0) {
        pageWidth = m_editor->viewport()->width() - 2 * m_editor->document()->documentMargin();
    }

    const qreal width = pageWidth * percent / 100.0;
    m_tools.applySize(QSizeF(width, width * natural.height() / natural.width()));
}

void DocumentPictureActions::setOriginalSize()
{
    m_tools.applySize(m_tools.naturalSize());
}

void DocumentPictureActions::setAlignment(Qt::Alignment alignment)
{
    if (!m_tools.hasSelection()) {
        return;
    }

    // The alignment of the paragraph the picture sits in. §6 says a picture
    // sits on its own line, so aligning the line aligns the picture — and a
    // paragraph alignment survives the HTML round trip, which the custom
    // properties this module measured did not.
    QTextCursor      line  = m_tools.selectedCursor();
    QTextBlockFormat block = line.blockFormat();
    block.setAlignment(alignment);
    line.setBlockFormat(block);
    m_editor->viewport()->update();
}

void DocumentPictureActions::replacePicture()
{
    if (!m_tools.hasSelection()) {
        return;
    }

    QStringList patterns;
    for (const QByteArray& format : QImageReader::supportedImageFormats()) {
        patterns.append(QStringLiteral("*.%1").arg(QString::fromLatin1(format)));
    }

    const QString chosen = QFileDialog::getOpenFileName(
        m_editor, tr("Replace picture"), QString(),
        tr("Pictures (%1)").arg(patterns.join(QLatin1Char(' '))));
    if (chosen.isEmpty()) {
        return;
    }

    const QImage replacement(chosen);
    if (replacement.isNull()) {
        QMessageBox::warning(m_editor, tr("Could not read the picture"),
                             tr("That file could not be read as a picture."));
        return;
    }

    // The new picture takes the old one's width, so replacing a photograph
    // does not undo the sizing that was done around it.
    const qreal width = m_tools.selectedSize().width();

    QTextCursor edit = m_tools.selectedCursor();
    edit.removeSelectedText();
    m_editor->setTextCursor(edit);

    QString error;
    if (!m_editor->insertStoredImage(replacement, &error)) {
        QMessageBox::warning(m_editor, tr("Could not insert the picture"),
                             error.isEmpty() ? tr("That picture could not be stored.") : error);
        m_tools.clearSelection();
        return;
    }

    m_tools.reselectEndingAt(m_editor->textCursor().position());
    if (width > 0) {
        m_tools.applySize(
            QSizeF(width, width * replacement.height() / qreal(replacement.width())));
    }
}

void DocumentPictureActions::deletePicture()
{
    if (!m_tools.hasSelection()) {
        return;
    }
    QTextCursor edit = m_tools.selectedCursor();
    edit.removeSelectedText();
    m_editor->setTextCursor(edit);
    m_tools.clearSelection();
}

void DocumentPictureActions::addItemsTo(QMenu* menu)
{
    if (!menu || !m_tools.hasSelection()) {
        return;
    }

    if (!menu->isEmpty()) {
        menu->addSeparator();
    }

    QMenu* size = menu->addMenu(tr("Size"));
    size->setObjectName(QStringLiteral("pictureSizeMenu"));
    for (const int percent : {25, 50, 75, 100}) {
        QAction* action = size->addAction(tr("%1 % of the page width").arg(percent));
        action->setObjectName(QStringLiteral("pictureSize%1Action").arg(percent));
        connect(action, &QAction::triggered, this, [this, percent] { setWidthPercent(percent); });
    }
    QAction* original = size->addAction(tr("Original size"));
    original->setObjectName(QStringLiteral("pictureOriginalSizeAction"));
    connect(original, &QAction::triggered, this, &DocumentPictureActions::setOriginalSize);

    QMenu* align = menu->addMenu(tr("Align"));
    align->setObjectName(QStringLiteral("pictureAlignMenu"));
    const struct {
        const char*   name;
        QString       text;
        Qt::Alignment alignment;
    } alignments[] = {
        {"pictureAlignLeftAction", tr("Left"), Qt::AlignLeft},
        {"pictureAlignCentreAction", tr("Centre"), Qt::AlignHCenter},
        {"pictureAlignRightAction", tr("Right"), Qt::AlignRight},
    };
    for (const auto& one : alignments) {
        QAction* action = align->addAction(one.text);
        action->setObjectName(QString::fromLatin1(one.name));
        const Qt::Alignment alignment = one.alignment;
        connect(action, &QAction::triggered, this, [this, alignment] { setAlignment(alignment); });
    }

    QAction* replace = menu->addAction(tr("Replace picture…"));
    replace->setObjectName(QStringLiteral("pictureReplaceAction"));
    connect(replace, &QAction::triggered, this, &DocumentPictureActions::replacePicture);

    QAction* remove = menu->addAction(tr("Delete picture"));
    remove->setObjectName(QStringLiteral("pictureDeleteAction"));
    connect(remove, &QAction::triggered, this, &DocumentPictureActions::deletePicture);
}
