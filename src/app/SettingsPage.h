#pragma once

#include <QList>
#include <QString>
#include <QWidget>

class AlertThresholdSettings;
class AppSettingRepository;
class AttachmentFolderSettings;
class DatabaseBackupSettings;
class IModule;
class InstallationContext;
class QSqlDatabase;
class QTabWidget;
class VesselRepository;
class VesselTypeSettings;

// The Settings screen (settings-app-setting-spec §6), **in tabs**
// (step4-followups-spec.md §3):
//
//     [ Alerts ] [ Attachment folders ] [ Vessel types ] [ Database backup ]
//
// It was one column of four sections. By step 4 that column needed 826
// pixels of height before it would show anything at all — and because the
// shell shows its screens in a QStackedWidget, whose minimum is the largest
// minimum of its pages, that made **the whole window** 887 pixels tall and
// impossible to shrink. The developer's missing Save button in the Documents
// editor was this page's doing, two screens away. §2 asked for the cause to
// be proved before fixing it; `tests/app/tst_WindowFits.cpp` is that proof.
//
// So every tab sits **inside a QScrollArea**. A page that needs more room
// than it has now scrolls instead of pushing the window taller, which is
// §2's second rule and the reason this cannot come back.
//
// This class is now a tab host and nothing else: each tab is its own widget
// (CLAUDE.md §9), and a later module that needs settings adds a tab without
// anything else moving (§3).
class SettingsPage : public QWidget
{
    Q_OBJECT

public:
    // Takes the vessel repository as well as the settings row, because the
    // per-vessel attachment folders (certificate-attachment-addendum-spec §2)
    // are a setting too — just one stored on `vessel` rather than in
    // `app_setting`, since the folder belongs to the vessel and not to this
    // installation's preferences.
    // connection, installation and dataFolder are here for the database
    // backup section (database-backup-spec §3). The folder is passed in
    // rather than looked up, so only main() names the real one and a test can
    // point this at a QTemporaryDir (§6).
    SettingsPage(AppSettingRepository&      settings,
                 VesselRepository&          vessels,
                 QSqlDatabase&              connection,
                 const InstallationContext& installation,
                 const QString&             dataFolder,
                 const QList<IModule*>&     modules,
                 QWidget*                   parent = nullptr);

    // Re-reads every tab: the stored settings row, the fleet's folders, the
    // vessel types and the backup state.
    void reload();

    // Brings the **Database backup** tab forward
    // (documents-discoverability-spec.md §7, step4-followups-spec.md §3): the
    // startup line about a backup that did not run is a link, and this is
    // where it lands. Selecting the tab is now the whole of it — there is no
    // long page left to scroll down.
    void showDatabaseBackup();

    // Which tab is on display, for the tests and for the remembered choice.
    QTabWidget* tabs() const { return m_tabs; }

    // Tests point this at a throwaway .ini file so they never read or write
    // the developer's own settings (CLAUDE.md §10.1) — the same override
    // TableHeaderSettings and BackupSettings have. An empty path clears it.
    static void setSettingsFileOverride(const QString& filePath);

private:
    // Wraps one tab's widget in a scroll area and adds it (§3). The scroll
    // area is what keeps a long tab from making the window taller.
    void addTab(QWidget* page, const QString& title, const QString& objectName);

    // §3: "the last tab used is remembered".
    void restoreLastTab();
    void rememberTab(int index);

    QTabWidget* m_tabs = nullptr;

    // Alert thresholds, and the one tab with a Save button of its own (§3).
    AlertThresholdSettings* m_alerts = nullptr;

    // Saves itself the moment a folder is chosen, rather than waiting for a
    // Save button: choosing a folder moves files, which is not something to
    // leave sitting in a form as an unsaved change.
    AttachmentFolderSettings* m_attachmentFolders = nullptr;

    // document-control-register-spec.md §4. Written as each change is made,
    // like the folders above.
    VesselTypeSettings* m_vesselTypes = nullptr;

    // Its own widget for the same reason (database-backup-spec §3).
    DatabaseBackupSettings* m_databaseBackup = nullptr;
};
