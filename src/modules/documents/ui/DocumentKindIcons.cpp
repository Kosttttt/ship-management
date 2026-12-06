#include "modules/documents/ui/DocumentKindIcons.h"

#include "modules/documents/domain/DocumentRevisionLine.h"
#include "modules/documents/domain/DocumentWords.h"

#include <QApplication>
#include <QCoreApplication>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QStyle>

namespace {

// One size, drawn once and kept. A QIcon scales it where a view asks for
// something else, and a tree row never asks for much more than this.
constexpr int kSize = 16;

QString translated(const char* text)
{
    return QCoreApplication::translate("DocumentKindIcons", text);
}

QIcon standard(QStyle::StandardPixmap which)
{
    // The application's own style, so the icons match the rest of the window
    // on each platform rather than being drawn by this file on all three.
    if (QApplication::style() == nullptr) {
        return QIcon();
    }
    return QApplication::style()->standardIcon(which);
}

// A book seen from the front: a cover with a spine down its left edge. Enough
// to tell a manual from a stack of circulars at 16 pixels, which is all an
// icon in a tree has to do.
QIcon drawnManual()
{
    QPixmap pixmap(kSize, kSize);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, false);

    const QColor cover(0x2e, 0x5c, 0x8a);
    painter.setPen(cover.darker(130));
    painter.setBrush(cover);
    painter.drawRect(2, 1, 11, 13);

    // The spine, and two lines of "text" so it reads as something written in
    // rather than a blue box.
    painter.setPen(Qt::NoPen);
    painter.setBrush(cover.darker(160));
    painter.drawRect(2, 1, 3, 14);
    painter.setBrush(QColor(0xff, 0xff, 0xff, 200));
    painter.drawRect(7, 4, 5, 1);
    painter.drawRect(7, 7, 5, 1);
    painter.drawRect(7, 10, 3, 1);

    return QIcon(pixmap);
}

// Three sheets offset from one another: a collection is pages published one
// at a time, and a stack is what that looks like.
QIcon drawnCollection()
{
    QPixmap pixmap(kSize, kSize);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, false);

    const QColor sheet(0xf7, 0xf7, 0xf2);
    const QColor edge(0x7a, 0x7a, 0x74);
    for (int i = 2; i >= 0; --i) {
        painter.setPen(edge);
        painter.setBrush(sheet);
        painter.drawRect(1 + i * 2, 1 + i * 2, 10, 10);
    }

    return QIcon(pixmap);
}

} // namespace

QIcon DocumentKindIcons::folder()
{
    return standard(QStyle::SP_DirIcon);
}

QIcon DocumentKindIcons::forKind(SpaceKind kind)
{
    switch (kind) {
    case SpaceKind::Manual: {
        static const QIcon manual = drawnManual();
        return manual;
    }
    case SpaceKind::Collection: {
        static const QIcon collection = drawnCollection();
        return collection;
    }
    case SpaceKind::File:
        // An external PDF or Word document really is a file, so the platform's
        // own file icon is the honest picture of it.
        return standard(QStyle::SP_FileIcon);
    case SpaceKind::Unset:
        break;
    }
    return QIcon();
}

QString DocumentKindIcons::tooltipFor(SpaceKind kind, std::optional<int> revision)
{
    const QString name = DocumentWords::kindCapitalised(kind);
    if (!revision.has_value()) {
        return name;
    }
    // "Manual · Rev 4" (§4). The middle dot rather than a dash: it reads as
    // two facts about one thing rather than a range.
    return translated("%1 · %2").arg(name, DocumentRevisionLine::label(*revision));
}

QString DocumentKindIcons::folderTooltip()
{
    return translated("Folder");
}
