#pragma once

#include "core/LookupItemRepository.h"

#include <QString>
#include <QWidget>

class InstallationContext;
class QSqlDatabase;
class VesselArchiveActions;
class VesselRepository;
class QCheckBox;
class QTableWidget;
class QTableWidgetItem;

// OFFICE only: the fleet list (vessel-crud-spec §4).
//
// A QTableWidget rather than a model/view pair. With four text columns and a
// small fleet it is far less machinery for the same result; the certificate
// list in step 8 has real sorting and filtering needs and will earn a proper
// QAbstractTableModel then (CLAUDE.md §10 — no abstraction without a reason).
class VesselListWidget : public QWidget
{
    Q_OBJECT

public:
    // The connection and the installation are here only for the editable
    // vessel-type list (document-control-register-spec.md §4), which the edit
    // dialog offers. This screen owns that repository rather than being
    // handed one, the same way VesselTypeSettings does: it is one short list,
    // and threading it down from main() would be more plumbing than the list
    // is worth.
    VesselListWidget(VesselRepository& repository, QSqlDatabase& connection,
                     const InstallationContext& installation, QWidget* parent = nullptr);

    // Re-reads from the repository. Public so the window can refresh it.
    void reload();

signals:
    // Emitted after a successful add, edit, archive or restore. Nothing
    // outside this screen needed to know when the fleet changed until the
    // certificates toolbar selector arrived, which is why the defect it fixes
    // went unnoticed (certificate-crud-spec §8.1).
    //
    // Archive and restore emit it for exactly that reason: without it the
    // repository would be correct while the toolbar kept offering an archived
    // vessel and showing its certificates (vessel-archive-spec §7).
    void vesselsChanged();

private:
    // The types the edit dialog offers, read fresh each time it opens (§4).
    QList<LookupItem> vesselTypes();

    void addVessel();
    void editVessel(QTableWidgetItem* item);

    VesselRepository&    m_repository;
    LookupItemRepository m_lookups;
    QTableWidget*     m_table        = nullptr;
    QCheckBox*        m_showArchived = nullptr;

    // Owns the Archive / Restore button and both actions (vessel-archive-spec
    // §10.2). This screen keeps the table, the reload and the edit dialog.
    VesselArchiveActions* m_archiveActions = nullptr;
};
