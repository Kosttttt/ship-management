#include "widgets/HouseDateEdit.h"

#include "core/HouseDate.h"

#include <QDateEdit>
#include <QKeyEvent>
#include <QLineEdit>

namespace {

// Marks an editor whose keys are already being watched, so a second apply()
// on the same field cannot stack a second filter and act on each keystroke
// twice. A dynamic property rather than findChild(), because the filter class
// below has no Q_OBJECT of its own and so cannot be found by its type.
const char* const kKeysInstalled = "houseDateSeparatorKeys";

bool isDigitKey(const QString& text)
{
    return text.size() == 1 && text.at(0).isDigit();
}

// The characters a person actually types between the parts of a date
// (certificate-updates-spec.md §4).
//
// Certificates are printed with every one of these. A flag state writes
// 16.12.2026, a class society writes 16-12-2026, and somebody reading off a
// scan types whichever is in front of them. All of them mean the same thing:
// "that part is finished, move on".
bool isSeparatorKey(const QString& text)
{
    if (text.size() != 1) {
        return false;
    }
    const QChar typed = text.at(0);
    return typed == QLatin1Char('/') || typed == QLatin1Char('.')
           || typed == QLatin1Char('-') || typed == QLatin1Char(' ')
           || typed == QLatin1Char(',');
}

// Makes every separator a person might type move on exactly one section, and
// puts the cursor on the first section when the field is entered
// (certificate-updates-spec.md §4).
//
// **Why this is not left to Qt.** A QDateEdit already does two useful things
// by itself: a section moves on by itself once another digit could not fit
// (16 can only be a day, so the next keystroke lands on the month), and a
// character that is not a digit is ignored. Between them, 16122026 and
// 16.12.2026 both give 16 December 2026 with no help at all.
//
// What Qt gets wrong is the separator the format is actually spelled with.
// Typing "/" asks Qt to step to the next section — on top of the step the
// finished day has already taken — so 16/12/2026 arrives as 16 January 2000
// with the 12 dropped into the year and overwritten. That is the one form a
// person is most likely to type, because it is the form the field is showing
// them.
//
// So every separator is intercepted here and the step is taken only when the
// digits have not already taken it. "Already" is a question this class can
// answer because it sees the keys in order: it remembers which section the
// last digit was typed into, and if the editor has moved on since, the
// separator has nothing left to do.
//
// An event filter rather than a QDateEdit subclass, because apply() is called
// on editors that already exist, inside dialogs this namespace knows nothing
// about. One filter per editor, parented to it, so it dies with it. §4 is
// explicit that this is handled here and "never per dialog".
class SeparatorKeys : public QObject
{
public:
    explicit SeparatorKeys(QDateEdit* edit)
        : QObject(edit)
        , m_edit(edit)
    {
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        Q_UNUSED(watched);

        if (event->type() == QEvent::KeyPress) {
            auto* key = static_cast<QKeyEvent*>(event);

            if (isDigitKey(key->text())) {
                // Noted before Qt handles it, because handling it is what may
                // move the editor on.
                m_sectionAtLastDigit = m_edit->currentSectionIndex();
                return false;
            }

            if (!isSeparatorKey(key->text())) {
                m_sectionAtLastDigit = kNoDigitYet; // arrow keys, Backspace, Tab…
                return false;
            }

            const int current = m_edit->currentSectionIndex();
            const bool movedOnAlready =
                m_sectionAtLastDigit != kNoDigitYet && current != m_sectionAtLastDigit;

            if (!movedOnAlready && current + 1 < m_edit->sectionCount()) {
                // Selected, not merely made current: setCurrentSectionIndex()
                // leaves the cursor in front of the section's digits, where
                // the next keystroke tries to prepend to them and is refused.
                // The editor's own auto-advance selects the section it moves
                // to, which is why the all-digit forms need nothing here.
                m_edit->setSelectedSection(m_edit->sectionAt(current + 1));
            }


            // Consumed either way, and never passed on to Qt: letting it
            // through is what caused the extra step this class exists to
            // prevent.
            m_sectionAtLastDigit = kNoDigitYet;
            return true;
        }

        if (event->type() == QEvent::FocusIn) {
            // §4: "Clicking or tabbing into the field selects the day
            // section, so typing replaces it."
            //
            // Both halves matter. Qt leaves the cursor wherever it last was,
            // which on a second visit to the field is the year — so 16122026
            // would be typed into the wrong end of the date. And the section
            // has to be *selected*, not merely current: with the cursor
            // sitting in front of an unselected "01", a typed 1 tries to make
            // the day 101 and is rejected, which looks exactly like a field
            // that has stopped taking input.
            //
            // Queued, not immediate: a click delivers the focus before the
            // press itself is handled, and QAbstractSpinBox sets its own
            // selection on the way through. Only this entry into the field
            // is affected; once inside, a click still picks whichever section
            // was clicked, because no further FocusIn arrives.
            QDateEdit* edit = m_edit;
            QMetaObject::invokeMethod(
                edit, [edit] { edit->setSelectedSection(edit->sectionAt(0)); },
                Qt::QueuedConnection);
            return false; // the editor still needs the event itself
        }

        return false;
    }

private:
    static constexpr int kNoDigitYet = -1;

    QDateEdit* m_edit = nullptr;

    // Which section the most recent digit was typed into, or kNoDigitYet when
    // the last key was not a digit. The whole state this class keeps.
    int m_sectionAtLastDigit = kNoDigitYet;
};

} // namespace

void HouseDateEdit::apply(QDateEdit* edit)
{
    if (edit == nullptr) {
        return;
    }
    // Both, and in this order. The locale is what decides how the editor
    // spells what it shows; the format alone left it writing December in
    // whatever language the machine was set to.
    edit->setLocale(HouseDate::locale());
    edit->setDisplayFormat(HouseDate::entryFormat());

    if (edit->property(kKeysInstalled).toBool()) {
        return;
    }
    edit->setProperty(kKeysInstalled, true);

    auto* keys = new SeparatorKeys(edit);
    edit->installEventFilter(keys);
}
