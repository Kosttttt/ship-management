#pragma once

#include <QDateTime>
#include <QObject>
#include <QString>

class QTimer;

// **When a draft writes itself** (documents-editor-redesign-spec.md §2).
//
// The timing is a decision, so it lives below the UI and the widgets only ask
// (§11, and `CLAUDE.md` §4.3: a widget may show a value, it may not decide
// what the value should be). This class holds no text and knows nothing about
// pages: it says *when* to save and *what to tell the reader*, and the screen
// does the writing.
//
// **A draft is not what the crew sees.** Only Publish creates a revision
// (document-management-spec.md §6.2), so saving a draft every three seconds
// cannot put an unapproved change on board a ship. That is what makes
// autosave safe here, and it is why this class exists rather than a
// save-on-every-keystroke: the risk of autosave is not publication, it is
// only churn.
//
// The reason it exists at all is `documents-editor-redesign-spec.md` §9.2 —
// the developer typed in a section, clicked another section, and the change
// was gone.
class DocumentAutosave : public QObject
{
    Q_OBJECT

public:
    // §2: "the draft is written 3 seconds after the last change".
    static constexpr int kIdleMilliseconds = 3000;

    // §2: a failed save is "retried every 10 s".
    static constexpr int kRetryMilliseconds = 10000;

    // What the status beside the title says (§2).
    enum class State {
        Clean,   // nothing typed since the page was opened or last saved
        Pending, // typed, waiting for the three seconds to run out
        Saving,  // handed to the screen, which has not reported back yet
        Saved,   // written
        Failed   // the write failed; the text is still here and is retried
    };

    explicit DocumentAutosave(QObject* parent = nullptr);

    // Tests set this down to a few milliseconds rather than waiting three
    // seconds per case; nothing else changes it.
    void setIdleInterval(int milliseconds);
    void setRetryInterval(int milliseconds);

    // Something was typed. Restarts the three seconds, so a burst of typing
    // writes once at the end of it rather than once per keystroke.
    void noteChange();

    // There is text that has not reached the database. True while Pending,
    // Saving or Failed — the three states in which leaving the page would
    // lose something.
    bool isPending() const;

    // **Save now**, if there is anything to save: emits saveNow() and moves
    // to Saving. This is what §2's immediate saves call — another section,
    // another document, another module, another library, closing the window,
    // and Publish.
    void flush();

    // The screen wrote the draft, or could not.
    void noteSaved();
    void noteFailed(const QString& reason);

    // The draft was discarded, or the editor opened on another page: there is
    // nothing outstanding and nothing to retry. Does **not** emit saveNow(),
    // which is the whole difference from flush().
    void forget();

    State     state() const { return m_state; }
    QString   failureReason() const { return m_reason; }
    QDateTime savedAtLocal() const { return m_savedAt; }

    // The one sentence the header shows, so that the words live with the
    // states they describe rather than in a widget that would have to know
    // all five.
    QString statusText() const;

signals:
    // Write the draft now. The screen is what knows which page and what text.
    void saveNow();

    // The status sentence changed, so the header should re-read it.
    void statusChanged();

private:
    void setState(State state);

    QTimer* m_idle  = nullptr;
    QTimer* m_retry = nullptr;

    State     m_state = State::Clean;
    QString   m_reason;
    QDateTime m_savedAt;
};
