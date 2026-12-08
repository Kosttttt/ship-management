#include "modules/documents/service/DocumentAutosave.h"

#include <QCoreApplication>
#include <QTimer>

namespace {

QString translated(const char* text)
{
    return QCoreApplication::translate("DocumentAutosave", text);
}

} // namespace

DocumentAutosave::DocumentAutosave(QObject* parent)
    : QObject(parent)
{
    // Single-shot and restarted on every change: three seconds after the
    // **last** keystroke, not three seconds after the first.
    m_idle = new QTimer(this);
    m_idle->setSingleShot(true);
    m_idle->setInterval(kIdleMilliseconds);
    connect(m_idle, &QTimer::timeout, this, &DocumentAutosave::flush);

    // Repeating: a save that fails because the database is locked or a disk
    // is full keeps being retried until it works or the reader leaves, and
    // leaving asks first (§2).
    m_retry = new QTimer(this);
    m_retry->setInterval(kRetryMilliseconds);
    connect(m_retry, &QTimer::timeout, this, &DocumentAutosave::flush);
}

void DocumentAutosave::setIdleInterval(int milliseconds)
{
    m_idle->setInterval(milliseconds);
}

void DocumentAutosave::setRetryInterval(int milliseconds)
{
    m_retry->setInterval(milliseconds);
}

void DocumentAutosave::noteChange()
{
    // A change while a failed save is waiting to be retried is still a
    // change: the retry timer is left running, because the next attempt
    // should carry the newer text and the idle timer may not have run out.
    m_idle->start();
    if (m_state != State::Failed) {
        setState(State::Pending);
    }
}

bool DocumentAutosave::isPending() const
{
    return m_state == State::Pending || m_state == State::Saving || m_state == State::Failed;
}

void DocumentAutosave::flush()
{
    m_idle->stop();
    if (!isPending()) {
        return; // nothing typed: saving would write the same text back
    }

    setState(State::Saving);
    emit saveNow();
}

void DocumentAutosave::noteSaved()
{
    m_idle->stop();
    m_retry->stop();
    m_reason.clear();

    // Local time on purpose: this is a clock reading for a person looking at
    // the screen, which `CLAUDE.md` §6.2 says is exactly when UTC is
    // converted. Nothing stores it.
    m_savedAt = QDateTime::currentDateTime();
    setState(State::Saved);
}

void DocumentAutosave::noteFailed(const QString& reason)
{
    m_reason = reason;
    m_retry->start();
    setState(State::Failed);
}

void DocumentAutosave::forget()
{
    m_idle->stop();
    m_retry->stop();
    m_reason.clear();
    setState(State::Clean);
}

QString DocumentAutosave::statusText() const
{
    switch (m_state) {
    case State::Clean:
        return QString();
    case State::Pending:
    case State::Saving:
        return translated("Draft · saving…");
    case State::Saved:
        // §2: "Draft · saved 10:42". Minutes, because seconds on a label that
        // updates every few seconds is movement without information.
        return translated("Draft · saved %1").arg(m_savedAt.toString(QStringLiteral("HH:mm")));
    case State::Failed:
        return translated("Not saved — %1").arg(m_reason);
    }
    return QString();
}

void DocumentAutosave::setState(State state)
{
    if (m_state == state) {
        return;
    }
    m_state = state;
    emit statusChanged();
}
