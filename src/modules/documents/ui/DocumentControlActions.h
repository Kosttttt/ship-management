#pragma once

#include <QObject>
#include <QString>

class DocumentControlWrites;
class DocumentAppliesTo;
class DocumentSpaceRepository;
class LookupItemRepository;
class VesselRepository;
class QWidget;

// The ⋯ menu's register actions: **Properties…**, **Record review…**,
// **Archive document…**, **Unarchive** and **Lists…**
// (document-control-register-spec.md §3.1, §3.5, §3.6, §4).
//
// Beside the other action classes in this folder rather than inside the
// screen, for the reason step 3c set out: one implementation per action,
// reachable from the toolbar, the right-click menu and the middle column
// alike, so the three cannot drift apart.
//
// A QObject only so it can report that something changed; everything it does
// is a dialog and a repository call.
class DocumentControlActions : public QObject
{
    Q_OBJECT

public:
    DocumentControlActions(DocumentSpaceRepository& documents, DocumentControlWrites& writes,
                           DocumentAppliesTo& appliesTo, LookupItemRepository& lookups,
                           VesselRepository& vessels, bool isOffice, QWidget* dialogParent);

    // Each takes the document it acts on. They answer false when nothing
    // happened — cancelled, or refused — so the caller knows not to reload.
    bool showProperties(const QString& documentId);
    bool recordReview(const QString& documentId);
    bool archive(const QString& documentId);
    bool unarchive(const QString& documentId);

    // §4. Not about a document at all, and offered whatever is selected.
    void showLists();

signals:
    // Something that the tree, the overview or the register shows has
    // changed.
    void changed();

private:
    // The one place that turns "could not" into a message, so every action
    // here says it the same way.
    void report(const QString& title, const QString& reason);

    DocumentSpaceRepository& m_documents;
    DocumentControlWrites&   m_writes;
    DocumentAppliesTo&       m_appliesTo;
    LookupItemRepository&    m_lookups;
    VesselRepository&        m_vessels;
    bool                     m_isOffice = false;
    QWidget*                 m_parent   = nullptr;
};
