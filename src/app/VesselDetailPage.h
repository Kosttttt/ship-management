#pragma once

#include "core/InstallationContext.h"
#include "core/LookupItemRepository.h"

#include <QWidget>

class QSqlDatabase;
class VesselEditForm;
class VesselRepository;
class QLabel;
class QPushButton;

// VESSEL only: the one ship this installation owns (vessel-crud-spec §4).
//
// The form is embedded directly, with no dialog chrome, because there is no
// list to return to — this screen is always on screen. "Discard changes"
// therefore reloads from the database rather than closing anything.
class VesselDetailPage : public QWidget
{
    Q_OBJECT

public:
    // The connection is here only for the editable vessel-type list
    // (document-control-register-spec.md §4), which this page owns its own
    // repository for — see VesselListWidget for why that is cheaper than
    // threading one down from main().
    VesselDetailPage(VesselRepository&          repository,
                     const InstallationContext& installation,
                     QSqlDatabase&              connection,
                     QWidget*                   parent = nullptr);

    // Re-reads this installation's vessel from the database.
    void reload();

private:
    void save();

    VesselRepository&   m_repository;
    // By value, never by reference — see InstallationContext.h.
    InstallationContext m_installation;

    // §4: the vessel types the form offers. Read on every reload, because
    // Settings can edit the list while this page is open.
    LookupItemRepository m_lookups;

    VesselEditForm*     m_form        = nullptr;
    QPushButton*        m_saveButton  = nullptr;
    QLabel*             m_statusLabel = nullptr;
};
