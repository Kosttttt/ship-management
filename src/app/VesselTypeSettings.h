#pragma once

#include "core/LookupItemRepository.h"

#include <QWidget>

class InstallationContext;
class LookupListEditor;
class QSqlDatabase;

// The **Vessel types** section of Settings
// (document-control-register-spec.md §4): the editable list a vessel's type
// is chosen from, and which a document's "applies to" ticks against (§5).
//
// Here, in app/, because §4 is explicit about why: "Vessel types are core
// because the vessel record is core", and Settings is core-owned UI. The
// module's own two lists are edited inside Documents, for the opposite
// reason — CLAUDE.md §7 says adding a module must not require changes in the
// shell.
//
// It owns its repository rather than being handed one. Settings is already
// given the connection and the installation for the backup section, and
// threading a fifth repository down from main() for one list would be more
// plumbing than the list is worth.
class VesselTypeSettings : public QWidget
{
    Q_OBJECT

public:
    VesselTypeSettings(QSqlDatabase& database, const InstallationContext& installation,
                       QWidget* parent = nullptr);

    // Re-reads the list, so Settings' Discard changes brings it back to what
    // is stored.
    void reload();

private:
    LookupItemRepository m_lookups;

    // Kept by pointer rather than found with findChild(), because
    // LookupListEditor is deliberately header-only and has no Q_OBJECT — so
    // there is no metaobject for findChild() to match it by.
    LookupListEditor* m_editor = nullptr;
};
