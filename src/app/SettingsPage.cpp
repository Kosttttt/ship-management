#include "app/SettingsPage.h"

#include "app/AlertThresholdSettings.h"
#include "app/AttachmentFolderSettings.h"
#include "app/DatabaseBackupSettings.h"
#include "app/IModule.h"
#include "app/VesselTypeSettings.h"

#include <QScrollArea>
#include <QSettings>
#include <QTabWidget>
#include <QVBoxLayout>

#include <memory>

namespace {

// Set only by tests. Process-wide, like TableHeaderSettings' own override,
// and for the same reason: there is no other way to keep a test out of the
// real per-user settings (CLAUDE.md §10.1).
QString g_settingsFileOverride;

std::unique_ptr<QSettings> openSettings()
{
    if (!g_settingsFileOverride.isEmpty()) {
        return std::make_unique<QSettings>(g_settingsFileOverride, QSettings::IniFormat);
    }
    // Lands under the organisation and application names main() sets.
    return std::make_unique<QSettings>();
}

// A user-interface preference, so QSettings rather than `app_setting`: "I was
// last in the backup tab" must not replicate to a ship in a sync.
const QString kLastTabKey = QStringLiteral("settings/lastTab");

// §3: the backup tab is the one another screen asks for by name, so its
// position is named rather than counted.
constexpr int kDatabaseBackupTab = 3;

} // namespace

void SettingsPage::setSettingsFileOverride(const QString& filePath)
{
    g_settingsFileOverride = filePath;
}

SettingsPage::SettingsPage(AppSettingRepository&      settings,
                           VesselRepository&          vessels,
                           QSqlDatabase&              connection,
                           const InstallationContext& installation,
                           const QString&             dataFolder,
                           const QList<IModule*>&     modules,
                           QWidget*                   parent)
    : QWidget(parent)
{
    m_tabs = new QTabWidget(this);
    m_tabs->setObjectName(QStringLiteral("settingsTabs"));

    m_alerts            = new AlertThresholdSettings(settings);
    m_attachmentFolders = new AttachmentFolderSettings(vessels);
    m_vesselTypes       = new VesselTypeSettings(connection, installation);
    m_databaseBackup    = new DatabaseBackupSettings(connection, installation, dataFolder);

    // The order §3 gives: the thresholds are what somebody opens Settings
    // for, and a backup is what they come looking for once.
    addTab(m_alerts, tr("Alerts"), QStringLiteral("alertsTab"));
    addTab(m_attachmentFolders, tr("Attachment folders"),
           QStringLiteral("attachmentFoldersTab"));
    addTab(m_vesselTypes, tr("Vessel types"), QStringLiteral("vesselTypesTab"));
    addTab(m_databaseBackup, tr("Database backup"), QStringLiteral("databaseBackupTab"));

    // **§3.5: one tab for each module that has settings of its own**, and
    // nothing for one that has not. After the core tabs, because these
    // four are about the installation and a module's are about the module.
    //
    // This page names no module and includes no module header: it asks the
    // registry's list, which is how adding a module stays a change to that
    // module alone (CLAUDE.md §7).
    // Not kept in a member: addTab() reparents the page into its scroll
    // area, and reload() has nothing to say to a page whose interface this
    // class does not know. Documents' lists read themselves as they are
    // edited, which is how the same editors behave in their own dialog.
    for (IModule* module : modules) {
        QWidget* page = module->createSettingsPage(nullptr);
        if (page == nullptr) {
            continue;
        }
        addTab(page, module->displayName(),
               QStringLiteral("%1SettingsTab").arg(module->id()));
    }

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_tabs);

    restoreLastTab();
    connect(m_tabs, &QTabWidget::currentChanged, this,
            [this](int index) { rememberTab(index); });
}

void SettingsPage::addTab(QWidget* page, const QString& title, const QString& objectName)
{
    // **The scroll area is the point** (§2, §3): it has a modest minimum
    // height of its own, so however tall its contents are, this page — and
    // therefore the window — stays small enough to fit a laptop screen. A tab
    // that outgrows its room scrolls, rather than being squeezed into
    // half-drawn buttons, which is what the developer's screenshot showed.
    auto* scroller = new QScrollArea(m_tabs);
    scroller->setObjectName(objectName);
    scroller->setWidgetResizable(true); // the page follows the tab's width
    scroller->setFrameShape(QFrame::NoFrame);

    // A margin on the inner page rather than on the scroll area, so the
    // scroll bar sits at the edge where it belongs.
    page->setContentsMargins(12, 12, 12, 12);
    scroller->setWidget(page); // which makes the page the scroller's child

    m_tabs->addTab(scroller, title);
}

void SettingsPage::restoreLastTab()
{
    const std::unique_ptr<QSettings> settings = openSettings();
    const int                        last     = settings->value(kLastTabKey, 0).toInt();

    // Bounds-checked rather than trusted: a settings file written by a
    // version with five tabs must not leave this one pointing at nothing.
    if (last >= 0 && last < m_tabs->count()) {
        m_tabs->setCurrentIndex(last);
    }
}

void SettingsPage::rememberTab(int index)
{
    if (index < 0) {
        return;
    }
    const std::unique_ptr<QSettings> settings = openSettings();
    settings->setValue(kLastTabKey, index);
}

void SettingsPage::reload()
{
    // Each in turn, and none of them conditional on the others: a settings
    // row that cannot be read says nothing about whether the fleet's folders
    // can be.
    if (m_alerts != nullptr) {
        m_alerts->reload();
    }
    if (m_attachmentFolders != nullptr) {
        m_attachmentFolders->reload();
    }
    if (m_vesselTypes != nullptr) {
        m_vesselTypes->reload();
    }
    if (m_databaseBackup != nullptr) {
        m_databaseBackup->reload();
    }
}

void SettingsPage::showDatabaseBackup()
{
    if (m_databaseBackup == nullptr || m_tabs == nullptr) {
        return;
    }

    // Re-read first: the message that brought the reader here says the backup
    // did not run, and the section's own "last automatic backup" line must
    // agree with it.
    m_databaseBackup->reload();

    m_tabs->setCurrentIndex(kDatabaseBackupTab);
    m_databaseBackup->setFocus(Qt::OtherFocusReason);
}
