#include "modules/documents/ui/DocumentEditorIcons.h"

#include "modules/documents/ui/DocumentBoxes.h"

#include <QApplication>
#include <QFont>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QStyle>

namespace {

constexpr int kSize = 16;

QColor ink()
{
    // The window's own text colour, so the icons stay legible on a dark
    // theme instead of being drawn black on near-black.
    return QApplication::palette().color(QPalette::WindowText);
}

QPixmap blank()
{
    QPixmap pixmap(kSize, kSize);
    pixmap.fill(Qt::transparent);
    return pixmap;
}

// A letter drawn as its own icon: B bold, I italic, U underlined.
QIcon letter(const QString& glyph, bool bold, bool italic, bool underline)
{
    QPixmap  pixmap = blank();
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    QFont font = QApplication::font();
    font.setPixelSize(13);
    font.setBold(bold);
    font.setItalic(italic);
    font.setUnderline(underline);
    painter.setFont(font);
    painter.setPen(ink());
    painter.drawText(pixmap.rect(), Qt::AlignCenter, glyph);
    return QIcon(pixmap);
}

// Three lines with a marker in front of each: the shape of both list icons.
QIcon listIcon(bool numbered)
{
    QPixmap  pixmap = blank();
    QPainter painter(&pixmap);
    painter.setPen(ink());

    QFont font = QApplication::font();
    font.setPixelSize(6);
    painter.setFont(font);

    for (int row = 0; row < 3; ++row) {
        const int y = 3 + row * 5;
        if (numbered) {
            painter.drawText(QRect(0, y - 3, 6, 6), Qt::AlignCenter,
                             QString::number(row + 1));
        } else {
            painter.setBrush(ink());
            painter.drawEllipse(QRect(1, y - 1, 3, 3));
            painter.setBrush(Qt::NoBrush);
        }
        painter.drawLine(7, y, 14, y);
    }
    return QIcon(pixmap);
}

// Three lines with an arrow saying which way they move.
QIcon indentIcon(bool rightwards)
{
    QPixmap  pixmap = blank();
    QPainter painter(&pixmap);
    painter.setPen(ink());

    for (int row = 0; row < 3; ++row) {
        const int y    = 3 + row * 5;
        const int left = row == 1 ? 7 : 2;
        painter.drawLine(left, y, 14, y);
    }

    // The arrowhead, on the middle line.
    QPainterPath head;
    if (rightwards) {
        head.moveTo(2, 5);
        head.lineTo(6, 8);
        head.lineTo(2, 11);
    } else {
        head.moveTo(6, 5);
        head.lineTo(2, 8);
        head.lineTo(6, 11);
    }
    head.closeSubpath();
    painter.setBrush(ink());
    painter.drawPath(head);
    return QIcon(pixmap);
}

// A triangle with an exclamation mark, filled in the box's own colour — so
// Warning, Caution and Note are told apart by colour as well as by shape,
// which is how they are told apart on the page.
QIcon boxIcon(DocumentBoxes::Kind kind, bool triangle)
{
    QPixmap  pixmap = blank();
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QColor edge = DocumentBoxes::edgeColour(kind);
    painter.setPen(edge);
    painter.setBrush(DocumentBoxes::fillColour(kind));

    if (triangle) {
        QPainterPath path;
        path.moveTo(8, 1);
        path.lineTo(15, 14);
        path.lineTo(1, 14);
        path.closeSubpath();
        painter.drawPath(path);
    } else {
        painter.drawEllipse(QRect(1, 1, 13, 13));
    }

    QFont font = QApplication::font();
    font.setPixelSize(9);
    font.setBold(true);
    painter.setFont(font);
    painter.setPen(edge);
    painter.drawText(QRect(1, triangle ? 3 : 1, 14, 13), Qt::AlignCenter,
                     triangle ? QStringLiteral("!") : QStringLiteral("i"));
    return QIcon(pixmap);
}

QIcon standard(QStyle::StandardPixmap which)
{
    if (QApplication::style() == nullptr) {
        return QIcon();
    }
    return QApplication::style()->standardIcon(which);
}

} // namespace

// Qt has these two, and they are the arrows every application uses for them.
QIcon DocumentEditorIcons::undo()
{
    return standard(QStyle::SP_ArrowBack);
}

QIcon DocumentEditorIcons::redo()
{
    return standard(QStyle::SP_ArrowForward);
}

QIcon DocumentEditorIcons::bold()
{
    return letter(QStringLiteral("B"), true, false, false);
}

QIcon DocumentEditorIcons::italic()
{
    return letter(QStringLiteral("I"), false, true, false);
}

QIcon DocumentEditorIcons::underline()
{
    return letter(QStringLiteral("U"), false, false, true);
}

QIcon DocumentEditorIcons::bullets()
{
    return listIcon(/*numbered=*/false);
}

QIcon DocumentEditorIcons::numbering()
{
    return listIcon(/*numbered=*/true);
}

QIcon DocumentEditorIcons::indent()
{
    return indentIcon(/*rightwards=*/true);
}

QIcon DocumentEditorIcons::outdent()
{
    return indentIcon(/*rightwards=*/false);
}

QIcon DocumentEditorIcons::table()
{
    QPixmap  pixmap = blank();
    QPainter painter(&pixmap);
    painter.setPen(ink());
    painter.drawRect(1, 2, 13, 11);
    painter.drawLine(1, 6, 14, 6);  // under the header row
    painter.drawLine(1, 9, 14, 9);
    painter.drawLine(5, 2, 5, 13);
    painter.drawLine(10, 2, 10, 13);
    return QIcon(pixmap);
}

QIcon DocumentEditorIcons::picture()
{
    QPixmap  pixmap = blank();
    QPainter painter(&pixmap);
    painter.setPen(ink());
    painter.drawRect(1, 3, 13, 10);

    // A hill and a sun: the universal "this is a picture".
    painter.setBrush(ink());
    painter.drawEllipse(QRect(4, 5, 3, 3));
    QPainterPath hill;
    hill.moveTo(2, 12);
    hill.lineTo(7, 8);
    hill.lineTo(10, 12);
    hill.closeSubpath();
    painter.drawPath(hill);
    return QIcon(pixmap);
}

QIcon DocumentEditorIcons::link()
{
    QPixmap  pixmap = blank();
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);

    QPen pen(ink());
    pen.setWidth(2);
    painter.setPen(pen);

    // Two links of a chain, at an angle.
    painter.drawArc(QRect(1, 5, 8, 8), 45 * 16, 180 * 16);
    painter.drawArc(QRect(7, 3, 8, 8), 225 * 16, 180 * 16);
    painter.drawLine(6, 9, 10, 6);
    return QIcon(pixmap);
}

QIcon DocumentEditorIcons::warningBox()
{
    return boxIcon(DocumentBoxes::Kind::Warning, /*triangle=*/true);
}

QIcon DocumentEditorIcons::cautionBox()
{
    return boxIcon(DocumentBoxes::Kind::Caution, /*triangle=*/true);
}

QIcon DocumentEditorIcons::noteBox()
{
    return boxIcon(DocumentBoxes::Kind::Note, /*triangle=*/false);
}
