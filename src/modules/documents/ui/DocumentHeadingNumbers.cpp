#include "modules/documents/ui/DocumentHeadingNumbers.h"

#include "modules/documents/domain/DocumentNumbering.h"
#include "modules/documents/ui/DocumentParagraphStyles.h"
#include "modules/documents/ui/DocumentRichEdit.h"

#include <QAbstractTextDocumentLayout>
#include <QEvent>
#include <QFontMetrics>
#include <QPainter>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextDocument>

namespace {

// Between the number and the text it belongs to.
constexpr int kGap = 8;

// **The font a heading's number is drawn in: the heading's own.** So
// "1.1" beside a Heading 1 is as large as the words it numbers.
//
// In one function because measuring and painting have to agree. They did
// not: widthNeeded() measured in the editor's body font while paintEvent
// drew in this one, so the strip was reserved too narrow and the painter,
// drawing right-aligned, cut the left off the number — a new heading read
// ".2" on screen (documents-editor-fixes-spec.md §2.9).
QFont fontOf(const QTextBlock& block)
{
    QFont font = block.charFormat().font();
    if (block.charFormat().fontPointSize() > 0) {
        font.setPointSizeF(block.charFormat().fontPointSize());
    }
    return font;
}

} // namespace

DocumentHeadingNumbers::DocumentHeadingNumbers(DocumentRichEdit* editor)
    : QWidget(editor)
    , m_editor(editor)
{
    // Painted by hand, never clicked: a press here belongs to the text.
    setAttribute(Qt::WA_TransparentForMouseEvents);

    m_editor->viewport()->installEventFilter(this);
    connect(m_editor->document(), &QTextDocument::contentsChanged, this,
            &DocumentHeadingNumbers::layOut);
    connect(m_editor->verticalScrollBar(), &QScrollBar::valueChanged, this,
            [this] { update(); });

    layOut();
}

void DocumentHeadingNumbers::setPageNumber(const QString& number)
{
    if (m_pageNumber == number) {
        return;
    }
    m_pageNumber = number;
    layOut();
}

QStringList DocumentHeadingNumbers::numbers() const
{
    if (m_pageNumber.isEmpty()) {
        // §4: "Collections are not numbered", and neither are their pages'
        // headings. Nothing to draw and no room to take.
        return {};
    }
    return DocumentNumbering::forHeadings(
        m_pageNumber, DocumentParagraphStyles::headingLevelsIn(m_editor->document()));
}

int DocumentHeadingNumbers::widthNeeded() const
{
    const QStringList drawn = numbers();
    if (drawn.isEmpty()) {
        return 0;
    }

    // As wide as the longest number this page holds, so "2.1.10.3" is not
    // clipped and a page of plain Heading 1s does not waste half the column.
    //
    // **Each number measured in the font it will be drawn in** — walking
    // the blocks exactly as paintEvent does, because a Heading 1's number
    // is half as large again as a Heading 3's and measuring them all in
    // the body font reserved too little room for any of them.
    int widest = 0;
    int index  = 0;
    for (QTextBlock block = m_editor->document()->begin();
         block.isValid() && index < drawn.size(); block = block.next()) {
        const int level = block.blockFormat().headingLevel();
        if (level < 1 || level > 3) {
            continue;
        }
        widest = qMax(widest,
                      QFontMetrics(fontOf(block)).horizontalAdvance(drawn.at(index)));
        ++index;
    }
    return widest + kGap;
}

void DocumentHeadingNumbers::reposition()
{
    setGeometry(m_editor->readingGutter(), 0, width(), m_editor->viewport()->height());
}

void DocumentHeadingNumbers::layOut()
{
    const int width = widthNeeded();

    // The editor leaves exactly this much room on its left, so the strip
    // never sits over a word.
    m_editor->reserveLeftMargin(width);

    setGeometry(m_editor->readingGutter(), 0, width, m_editor->viewport()->height());
    setVisible(width > 0);
    update();
}

// **The nearest heading at or above the cursor**, walked exactly as
// paintEvent walks: `numbers()` holds one entry per *heading*, not per
// block, so the index only advances on a heading. Counting per block was the
// first version of this, and it answered "1.1" for a cursor sitting in the
// paragraph above the first heading.
//
// One walk rather than a stored map: the document is re-numbered on every
// edit, and a map would be a second thing to keep right.
QString DocumentHeadingNumbers::numberAt(const QTextCursor& cursor) const
{
    const QStringList drawn = numbers();
    if (drawn.isEmpty() || m_editor == nullptr) {
        return QString();
    }

    const int wanted = cursor.blockNumber();
    QString   found;
    int       index = 0;
    for (QTextBlock block = m_editor->document()->begin(); block.isValid();
         block = block.next()) {
        // A heading below the cursor is not what the cursor is in.
        if (block.blockNumber() > wanted) {
            break;
        }
        const int level = block.blockFormat().headingLevel();
        if (level >= 1 && level <= 3 && index < drawn.size()) {
            found = drawn.at(index);
            ++index;
        }
    }
    return found;
}

void DocumentHeadingNumbers::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);

    const QStringList drawn = numbers();
    if (drawn.isEmpty()) {
        return;
    }

    QPainter painter(this);
    painter.setPen(palette().color(QPalette::Disabled, QPalette::WindowText));

    int index = 0;
    for (QTextBlock block = m_editor->document()->begin();
         block.isValid() && index < drawn.size(); block = block.next()) {
        const int level = block.blockFormat().headingLevel();
        if (level < 1 || level > 3) {
            continue;
        }

        // The top of the heading's own first line, in the strip's
        // coordinates — which are the viewport's, since the two are the same
        // height and start together.
        const QRectF line = m_editor->document()->documentLayout()->blockBoundingRect(block);
        const int    top =
            qRound(line.top()) - m_editor->verticalScrollBar()->value()
            + qRound(m_editor->document()->documentMargin());

        // The heading's own font — the same one widthNeeded() reserved
        // room for.
        const QFont font = fontOf(block);
        painter.setFont(font);

        const QFontMetrics metrics(font);
        painter.drawText(QRect(0, top, width() - kGap, metrics.height()),
                         Qt::AlignRight | Qt::AlignTop, drawn.at(index));
        ++index;
    }
}

bool DocumentHeadingNumbers::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_editor->viewport() && event->type() == QEvent::Resize) {
        layOut();
    }
    return QWidget::eventFilter(watched, event);
}
