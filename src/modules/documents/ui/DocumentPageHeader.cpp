#include "modules/documents/ui/DocumentPageHeader.h"

#include <QApplication>
#include <QColor>
#include <QFont>
#include <QHBoxLayout>
#include <QToolButton>
#include <QLabel>
#include <QLineEdit>
#include <QVBoxLayout>

DocumentPageHeader::DocumentPageHeader(QWidget* parent)
    : QWidget(parent)
{
    // §7's line. Secondary text: it is context, and the title is what the
    // reader's eye should land on.
    m_headerLine = new QLabel(QString(), this);
    m_headerLine->setObjectName(QStringLiteral("documentHeaderLine"));
    m_headerLine->setWordWrap(true);
    m_headerLine->setEnabled(false);

    // §4: the computed number, in front of the title box and outside it.
    m_number = new QLabel(QString(), this);
    m_number->setObjectName(QStringLiteral("pageNumberLabel"));

    m_title = new QLineEdit(this);
    m_title->setObjectName(QStringLiteral("pageTitleEdit"));
    m_title->setFrame(false); // §2: "edited in place", not in a box of its own
    m_title->setPlaceholderText(tr("Untitled"));

    // The title is the biggest thing on the page, as it is in Confluence and
    // in Word: a heading you happen to be able to type into.
    QFont titleFont = m_title->font();
    titleFont.setPointSize(titleFont.pointSize() + 4);
    titleFont.setBold(true);
    m_title->setFont(titleFont);
    m_number->setFont(titleFont);

    m_status = new QLabel(QString(), this);
    m_status->setObjectName(QStringLiteral("pageStatusLabel"));
    m_status->setEnabled(false);

    auto* titleRow = new QHBoxLayout;
    titleRow->setContentsMargins(0, 0, 0, 0);
    titleRow->addWidget(m_number);
    titleRow->addWidget(m_title, 1);
    // §3: Reading mode. Checkable, so its own look says which state the
    // screen is in without a second label.
    m_reading = new QToolButton(this);
    m_reading->setObjectName(QStringLiteral("readingModeButton"));
    m_reading->setText(tr("Reading mode"));
    m_reading->setToolTip(tr("Reading mode (F11) — the panels go and the text is "
                            "centred and a little larger. Esc leaves."));
    m_reading->setCheckable(true);
    m_reading->setToolButtonStyle(Qt::ToolButtonTextOnly);
    connect(m_reading, &QToolButton::clicked, this, &DocumentPageHeader::readingModeToggled);

    titleRow->addWidget(m_status);
    titleRow->addWidget(m_reading);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_headerLine);
    layout->addLayout(titleRow);

    connect(m_title, &QLineEdit::textEdited, this, &DocumentPageHeader::titleEdited);

    showNothing(QString());
}

void DocumentPageHeader::showNothing(const QString& message)
{
    m_headerLine->setText(message);
    m_number->clear();
    m_number->setVisible(false);
    m_title->clear();
    m_title->setVisible(false);
    m_status->clear();
}

void DocumentPageHeader::showFor(const DocumentPageState& state, const DocumentSpace& space,
                                 const QString& revisionLine, const QString& numberPrefix,
                                 bool editable)
{
    // §7: "SMS-DM-02 · Deck Manual · Rev 3 in force", with the number left
    // out when the document has not been given one yet (step 4's properties
    // make it optional until Rev 0).
    QStringList parts;
    if (!space.documentNumber.isEmpty()) {
        parts.append(space.documentNumber);
    }
    if (!space.name.isEmpty()) {
        parts.append(space.name);
    }

    // §7's three cases. Archived wins: a withdrawn document is read-only
    // whatever revision it reached.
    if (space.isArchived()) {
        parts.append(tr("Archived"));
    } else if (!revisionLine.isEmpty()) {
        parts.append(revisionLine);
    } else {
        parts.append(tr("No revision yet"));
    }
    m_headerLine->setText(parts.join(QStringLiteral(" · ")));

    m_number->setText(numberPrefix);
    m_number->setVisible(!numberPrefix.isEmpty());

    // The draft's title when there is one, so the box shows what is being
    // worked on rather than what was last published.
    m_title->setVisible(true);
    m_title->setText(state.page.hasDraft() ? state.page.draftTitle
                                           : (state.hasPublished ? state.published.title
                                                                 : state.page.draftTitle));

    // §2: a page this installation may not change opens read-only, and that
    // includes its title.
    m_title->setReadOnly(!editable);
}

void DocumentPageHeader::setStatus(const QString& text, bool failed)
{
    m_status->setText(text);

    // Red for a failed save (§2). A palette change rather than a stylesheet,
    // so it follows the running theme instead of hard-coding a colour that
    // may be invisible on a dark one.
    QPalette palette = m_status->palette();
    palette.setColor(QPalette::WindowText,
                     failed ? QColor(Qt::red) : QApplication::palette().color(QPalette::WindowText));
    m_status->setPalette(palette);

    // Enabled renders as ordinary text, disabled as secondary; a warning
    // should not be the faintest thing on the screen.
    m_status->setEnabled(failed);
}

void DocumentPageHeader::setReadingMode(bool on)
{
    const QSignalBlocker blocker(m_reading);
    m_reading->setChecked(on);
}

QString DocumentPageHeader::title() const
{
    return m_title->text().trimmed();
}

void DocumentPageHeader::selectTitle()
{
    m_title->setFocus();
    m_title->selectAll();
}

QString DocumentPageHeader::headerLine() const
{
    return m_headerLine->text();
}

QString DocumentPageHeader::statusText() const
{
    return m_status->text();
}
