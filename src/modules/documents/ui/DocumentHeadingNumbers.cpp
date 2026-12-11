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
    const QFontMetrics metrics(m_editor->font());
    int                widest = 0;
    for (const QString& number : drawn) {
        widest = qMax(widest, metrics.horizontalAdvance(number));
    }
    return widest + kGap;
}

void DocumentHeadingNumbers::layOut()
{
    const int width = widthNeeded();

    // The editor leaves exactly this much room on its left, so the strip
    // never sits over a word.
    m_editor->reserveLeftMargin(width);

    setGeometry(0, 0, width, m_editor->viewport()->height());
    setVisible(width > 0);
    update();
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

        // The number takes the heading's own font, so "1.1" beside a
        // Heading 1 is as large as the words it numbers.
        QFont font = block.charFormat().font();
        if (block.charFormat().fontPointSize() > 0) {
            font.setPointSizeF(block.charFormat().fontPointSize());
        }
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
