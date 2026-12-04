#pragma once

#include <QHash>
#include <QMainWindow>

class QHBoxLayout;
#include <QString>

class AppSettingRepository;
class AttentionLine;
class VesselSelectorBar;
class CertificateListWidget;
class IModule;
class InstallationContext;
class ModuleRegistry;
class VesselListWidget;
class VesselRepository;
class QSqlDatabase;
class QComboBox;
class QLabel;
class SettingsPage;
class StartupNoticeBar;
class QStackedWidget;

// The application shell: one header row, and the selected screen filling
// everything under it (documents-layout-spec.md §2.2).
//
// The header holds, left to right: the **section drop-down** that replaced
// the sidebar list, the vessel selector (OFFICE mode, and only for a section
// that uses it), the **attention line**, and whatever widget the current
// module contributes. The sidebar was a column of four words taking width
// from every screen for the whole session; a drop-down says the same thing
// and gives the width back (§2.1).
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    // connection and dataFolder are passed straight through to the Settings
    // page's database-backup section (database-backup-spec §3 and §6).
    MainWindow(const InstallationContext& installation,
               VesselRepository&          vessels,
               AppSettingRepository&      appSettings,
               ModuleRegistry&            modules,
               QSqlDatabase&              connection,
               const QString&             dataFolder,
               QWidget*                   parent = nullptr);

    // A line about something that happened while starting — today only the
    // automatic backup (database-backup-spec §4). Shown beside the node id
    // rather than instead of it, because both say what this copy is doing.
    //
    // documents-discoverability-spec.md §7: when the line is about a backup
    // that did not run, it says **why** and carries a link that opens
    // Settings → Database backup. §1 records the old line's problem — it
    // appeared every start, said nothing but "see Settings", and left the
    // reader to find the section themselves.
    //
    // `linkText` empty means a plain line with nothing to press.
    void showStartupNotice(const QString& text, const QString& linkText = QString());

    // Switches to Settings and brings its Database backup section forward.
    // Public because §7's link is the only caller, and because a test can
    // then ask that pressing the link lands there.
    void showDatabaseBackupSettings();

private:
    void buildHeaderAndPages(const InstallationContext& installation,
                             VesselRepository&          vessels,
                             AppSettingRepository&      appSettings,
                             ModuleRegistry&            modules,
                             QSqlDatabase&              connection,
                             const QString&             dataFolder);
    void buildVesselSelector(QWidget* header, QHBoxLayout* headerLayout);

    // §2.2: the vessel selector is shown only for a section that uses it,
    // and the current module's own header widget only while that module is
    // the section on display.
    void sectionChanged(int index);


    // alerts-spec.md §6, and §2.2 of the layout spec. Rewrites each module's
    // entry in the section drop-down with its current count, and rebuilds the
    // attention line from the same sweep — so the line and the counts can
    // never disagree, and neither can go stale while the window is open.
    void refreshAlertBadges();

    // The banner's View button: switch to that module's screen, scoped and
    // filtered to the vessel in question.
    void showAttentionFor(IModule* module, const QString& vesselId);

    // Tells every module which vessel is selected and lets each decide
    // whether it cares (document-management-spec.md §3.1).
    //
    // This is what stops the shell having to name a second module's screen
    // type the way it names CertificateListWidget below. That one piece of
    // direct wiring stays as it is — moving it onto the hook is a tidy-up for
    // its own round, not part of the module that introduced the hook.
    void announceSelectedVessel(const QString& vesselId);

    VesselRepository* m_vesselRepository = nullptr;

    // The status bar's own line, kept so a startup notice can be added to it
    // instead of replacing it.
    QString m_statusBase;

    // §7: the startup line, which renders a link. Created on the first
    // notice, since most starts have nothing to say.
    StartupNoticeBar* m_startupNotice = nullptr;

    // §7: where the startup line's link leads, and which drop-down entry
    // gets there. Remembered when the page is built, so the link does not
    // have to search for it.
    SettingsPage* m_settingsPage  = nullptr;
    int           m_settingsIndex = -1;

    // The sidebar list, as a drop-down (§2.2).
    QComboBox*      m_sections       = nullptr;
    QStackedWidget* m_pages          = nullptr;
    // "Vessel: V TRE" — its own widget, which knows the fleet; this window
    // decides only which sections show it (§2.2).
    VesselSelectorBar* m_vesselBar = nullptr;

    // Where the current module's own header widget goes, and the ones each
    // module made. Created once and shown one at a time, so switching
    // sections does not rebuild a search box and lose what was typed in it.
    QWidget*                 m_moduleHeaderArea = nullptr;
    QHash<IModule*, QWidget*> m_moduleHeaders;

    // OFFICE only, and only so the selector can be told when the fleet
    // changes underneath it.
    VesselListWidget* m_vesselList = nullptr;

    // OFFICE only. MainWindow drives the certificates screen directly rather
    // than through a general "vessel-scoped module" abstraction — with exactly
    // one per-vessel module, that abstraction would be solving a problem that
    // does not exist yet (certificate-crud-spec §3). The moment a second one
    // appears, this is the line to generalise.
    CertificateListWidget* m_certificates = nullptr;

    // Every registered module, for announceSelectedVessel(). Non-owning: the
    // registry owns them and outlives this window.
    QList<IModule*> m_modules;

    AttentionLine* m_attention = nullptr;

    // Which entry of the section drop-down belongs to which module, so a
    // badge can be rewritten and a drill-down can find the right page
    // (alerts-spec.md §6). The index is the same for the drop-down and the
    // stack, because they are filled together.
    QHash<IModule*, int> m_moduleSections;
};
