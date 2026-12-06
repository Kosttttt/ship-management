#include "modules/documents/ui/DocumentControlToolbarItems.h"

#include "modules/documents/ui/DocumentLibraryTargets.h"

#include <QAction>
#include <QCoreApplication>
#include <QMenu>

namespace {

QString translated(const char* text)
{
    return QCoreApplication::translate("DocumentLibraryToolbar", text);
}

} // namespace

void DocumentControlToolbarItems::addTo(QMenu* menu)
{
    properties   = menu->addAction(translated("Properties…"));
    recordReview = menu->addAction(translated("Record review…"));
    archive      = menu->addAction(translated("Archive document…"));
    unarchive    = menu->addAction(translated("Unarchive document"));
    menu->addSeparator();

    // §3.5 and §4: about the library rather than about one document.
    showArchived = menu->addAction(translated("Show archived"));
    showArchived->setCheckable(true);
    lists = menu->addAction(translated("Lists…"));

    properties->setObjectName(QStringLiteral("toolbarPropertiesAction"));
    recordReview->setObjectName(QStringLiteral("toolbarRecordReviewAction"));
    archive->setObjectName(QStringLiteral("toolbarArchiveAction"));
    unarchive->setObjectName(QStringLiteral("toolbarUnarchiveAction"));
    showArchived->setObjectName(QStringLiteral("toolbarShowArchivedAction"));
    lists->setObjectName(QStringLiteral("toolbarListsAction"));
}

void DocumentControlToolbarItems::update(const DocumentLibraryTargets& targets,
                                         bool                          libraryEditable,
                                         const QString&                readOnlyTooltip)
{
    // §3.1, §3.6: about one document, so they need one selected. A section of
    // a manual counts as its document — somebody with a section open is
    // looking at that document.
    const bool aDocument = !targets.documentId.isEmpty();

    // §3.1: "the same rule as editing the document". Properties is offered on
    // a read-only library so the control data can be read; the dialog is then
    // read-only, and the repository refuses a save either way.
    properties->setEnabled(aDocument);
    properties->setToolTip(aDocument ? QString()
                                     : translated("Choose a document to see its properties"));

    // §3.6: recording a review is a write.
    recordReview->setEnabled(aDocument && libraryEditable);
    recordReview->setToolTip(libraryEditable ? QString() : readOnlyTooltip);

    // §3.5: one or the other, never both — a document is either in use or
    // withdrawn, and two items would leave somebody choosing.
    archive->setVisible(!targets.documentIsArchived);
    unarchive->setVisible(targets.documentIsArchived);
    archive->setEnabled(aDocument && libraryEditable);
    unarchive->setEnabled(aDocument && libraryEditable);
    archive->setToolTip(libraryEditable ? QString() : readOnlyTooltip);
    unarchive->setToolTip(libraryEditable ? QString() : readOnlyTooltip);

    // §4: office only, and read-only on board rather than hidden — the crew
    // may look up what a change type means. The repository refuses the write.
    lists->setEnabled(true);

    // §3.5: always available. Showing the archived documents is a way of
    // looking, not a change, so a read-only library is no reason to withhold
    // it.
    showArchived->setEnabled(true);
}

QList<QAction*> DocumentControlToolbarItems::all() const
{
    return {properties, recordReview, archive, unarchive, showArchived, lists};
}
