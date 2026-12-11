#include "modules/documents/ui/DocumentPageSaveGuard.h"

#include "modules/documents/service/DocumentAutosave.h"
#include "modules/documents/ui/DocumentPageEditor.h"
#include "modules/documents/ui/DocumentPageHeader.h"
#include "modules/documents/ui/DocumentPageToolbar.h"

#include <QMessageBox>
#include <QPushButton>

DocumentPageSaveGuard::DocumentPageSaveGuard(DocumentPageHeader* header,
                                             DocumentPageToolbar* toolbar,
                                             DocumentPageEditor*  editorPage,
                                             QWidget*             dialogParent)
    : QObject(dialogParent)
    , m_header(header)
    , m_dialogParent(dialogParent)
{
    m_autosave = new DocumentAutosave(this);

    // §2: every change restarts the three seconds — in the body or in the
    // title, because a renamed section is a changed draft.
    connect(editorPage, &DocumentPageEditor::contentChanged, m_autosave,
            &DocumentAutosave::noteChange);
    connect(header, &DocumentPageHeader::titleEdited, m_autosave,
            &DocumentAutosave::noteChange);

    // The one place a save is actually asked for. Everything else — the three
    // seconds, Ctrl+S, leaving the page, closing the window — arrives here.
    connect(m_autosave, &DocumentAutosave::saveNow, this, &DocumentPageSaveGuard::saveNow);
    connect(m_autosave, &DocumentAutosave::statusChanged, this,
            &DocumentPageSaveGuard::showStatus);

    // Ctrl+S from inside the editor, and the Save button, both mean "now".
    connect(editorPage, &DocumentPageEditor::saveRequested, m_autosave,
            &DocumentAutosave::flush);
    connect(toolbar, &DocumentPageToolbar::saveRequested, m_autosave, &DocumentAutosave::flush);

    // §2: "Publish Rev N ... saves first, then opens the existing publish
    // dialog." Saving first is not a nicety — publishing a draft that has
    // three seconds left on the clock would publish the previous text.
    connect(toolbar, &DocumentPageToolbar::publishRequested, this, [this] {
        m_autosave->flush();
        emit publishRequested();
    });
    connect(toolbar, &DocumentPageToolbar::publishRevisionRequested, this, [this] {
        m_autosave->flush();
        emit publishRevisionRequested();
    });
}

void DocumentPageSaveGuard::flush()
{
    m_autosave->flush();
}

bool DocumentPageSaveGuard::isPending() const
{
    return m_autosave->isPending();
}

bool DocumentPageSaveGuard::hasFailed() const
{
    return m_autosave->state() == DocumentAutosave::State::Failed;
}

QString DocumentPageSaveGuard::failureReason() const
{
    return m_autosave->failureReason();
}

bool DocumentPageSaveGuard::isSaved() const
{
    return m_autosave->state() == DocumentAutosave::State::Saved;
}

void DocumentPageSaveGuard::forget()
{
    m_autosave->forget();
}

void DocumentPageSaveGuard::noteSaved()
{
    m_autosave->noteSaved();
}

void DocumentPageSaveGuard::noteFailed(const QString& reason)
{
    m_autosave->noteFailed(reason);
}

void DocumentPageSaveGuard::showStatus()
{
    m_header->setStatus(m_autosave->statusText(), hasFailed());
}

DocumentPageSaveGuard::AfterFailure DocumentPageSaveGuard::askAfterFailedSave()
{
    QMessageBox confirm(m_dialogParent);
    confirm.setIcon(QMessageBox::Warning);
    confirm.setWindowTitle(tr("This %1 has not been saved").arg(m_childWord));
    confirm.setText(tr("The change could not be saved: %1").arg(failureReason()));
    confirm.setInformativeText(
        tr("Leaving now throws away what you have typed. This cannot be undone."));
    QPushButton* keep = confirm.addButton(tr("Keep editing"), QMessageBox::RejectRole);
    confirm.addButton(tr("Discard these changes"), QMessageBox::DestructiveRole);
    confirm.setDefaultButton(keep);
    confirm.exec();

    if (confirm.clickedButton() == keep) {
        return AfterFailure::KeepEditing;
    }

    m_autosave->forget();
    return AfterFailure::Discard;
}

bool DocumentPageSaveGuard::askDiscardDraft()
{
    QMessageBox confirm(m_dialogParent);
    confirm.setIcon(QMessageBox::Question);
    confirm.setWindowTitle(tr("Discard draft?"));
    confirm.setText(tr("Put this %1 back to its published words?").arg(m_childWord));
    confirm.setInformativeText(
        tr("Everything written since the last revision is thrown away. This cannot be undone."));
    confirm.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    confirm.setDefaultButton(QMessageBox::No);
    if (confirm.exec() != QMessageBox::Yes) {
        return false;
    }

    // Nothing outstanding any more: the draft is about to stop existing, so
    // autosave must not write it back a moment later.
    m_autosave->forget();
    return true;
}
