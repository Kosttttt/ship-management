#pragma once

#include <QIcon>

// **The editor toolbar's icons** (documents-editor-redesign-spec.md §3:
// "Qt standard icons where they exist, otherwise drawn as 3c did — no new
// dependency").
//
// Nothing in QStyle means bold, bullets, indent or warning, so most of these
// are drawn with QPainter, the way DocumentKindIcons draws a manual and a
// collection. Drawn rather than shipped as .png files: nothing to install,
// nothing to scale wrongly on a high-DPI screen, and no new dependency —
// which §3 rules out.
//
// B, I and U are drawn as the letters themselves, bold, italic and
// underlined. That is what every word processor uses, so it needs no
// explaining, and it is a glyph rather than a picture of one.
namespace DocumentEditorIcons {

QIcon undo();
QIcon redo();

QIcon bold();
QIcon italic();
QIcon underline();

QIcon bullets();
QIcon numbering();
QIcon indent();
QIcon outdent();

QIcon table();
QIcon picture();
QIcon link();

QIcon warningBox();
QIcon cautionBox();
QIcon noteBox();

} // namespace DocumentEditorIcons
