#include "app/MainWindow.h"

#include "app/AttentionCounts.h"
#include "app/AttentionLine.h"
#include "app/AttentionNavigation.h"
#include "app/VesselSelectorBar.h"
#include "app/IModule.h"
#include "app/ModuleRegistry.h"
#include "app/SettingsPage.h"
#include "app/StartupNoticeBar.h"
#include "core/AppSettingRepository.h"
#include "app/VesselDetailPage.h"
#include "app/VesselListWidget.h"
#include "core/InstallationContext.h"
#include "core/Vessel.h"
#include "core/VesselRepository.h"
#include "modules/certificates/ui/CertificateListWidget.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStatusBar>
#include <QVBoxLayout>

namespace {

// first-run-wizard-spec §9: the mode is permanent, so it is set once at
// construction and never updated. Showing it at all times means a wrong choice
// at first run is noticed immediately rather than after data has been entered.
QString titleFor(const InstallationContext& installation)
{
    if (installation.mode() == InstallationMode::Vessel) {
        return MainWindow::tr("Ship Management System — VESSEL: %1 (%2)")
            .arg(installation.vesselName(), installation.vesselImoNumber());
    }
    return MainWindow::tr("Ship Management System — OFFICE");
}

} // namespace

MainWindow::MainWindow(const InstallationContext& installation,
                       VesselRepository&          vessels,
                       AppSettingRepository&      appSettings,
                       ModuleRegistry&            modules,
                       QSqlDatabase&              connection,
                       const QString&             dataFolder,
                       QWidget*                   parent)
    : QMainWindow(parent)
{
    setWindowTitle(titleFor(installation));
    resize(1100, 720);

    m_vesselRepository = &vessels;

    buildHeaderAndPages(installation, vessels, appSettings, modules, connection, dataFolder);

    if (installation.mode() == InstallationMode::Vessel) {
        // No selector to announce from — CLAUDE.md §3 hides it on a vessel,
        // which has only itself — so the one vessel this installation has is
        // announced once here. A module whose screen shows the vessel's name
        // needs to be told it even where there is no choice
        // (document-management-spec.md §3.1).
        announceSelectedVessel(installation.vesselId());
    }

    // The counts on the section drop-down and the attention line, from one
    // sweep (§2.2). No "already shown today" check any more: the line is
    // always there when something is outstanding, which is how
    // alerts-spec.md §8's "show it at start-up" is met now.
    Q_UNUSED(appSettings)
    refreshAlertBadges();

    // The first section decides what the header shows.
    sectionChanged(m_sections->currentIndex());

    m_statusBase = tr("Node: %1").arg(installation.nodeId());
    statusBar()->showMessage(m_statusBase);
}

void MainWindow::showStartupNotice(const QString& text, const QString& linkText)
{
    if (m_startupNotice == nullptr) {
        m_startupNotice = new StartupNoticeBar(statusBar(), m_statusBase);
        connect(m_startupNotice, &StartupNoticeBar::linkPressed, this,
                &MainWindow::showDatabaseBackupSettings);
    }
    m_startupNotice->show(text, linkText);
}

void MainWindow::showDatabaseBackupSettings()
{
    if (m_settingsIndex < 0 || m_settingsPage == nullptr) {
        return;
    }
    m_sections->setCurrentIndex(m_settingsIndex);
    m_settingsPage->showDatabaseBackup();
}

void MainWindow::buildHeaderAndPages(const InstallationContext& installation,
                                     VesselRepository&          vessels,
                                     AppSettingRepository&      appSettings,
                                     ModuleRegistry&            modules,
                                     QSqlDatabase&              connection,
                                     const QString&             dataFolder)
{
    // §2.2: the sidebar list becomes a drop-down at the top left. The same
    // sections, in the same order, so that what it says is the only thing
    // that changed.
    m_sections = new QComboBox(this);
    m_sections->setObjectName(QStringLiteral("sectionSelector"));
    m_sections->setMinimumWidth(190);

    m_pages = new QStackedWidget(this);

    // "Vessels" is fixed and always first. It is core, not a module
    // (CLAUDE.md §5), so it is present whatever feature modules exist. On a
    // vessel installation the entry is that vessel's own page, because there
    // is no fleet to list.
    m_sections->addItem(installation.mode() == InstallationMode::Vessel
                            ? tr("%1").arg(installation.vesselName())
                            : tr("Vessels"));
    if (installation.mode() == InstallationMode::Vessel) {
        m_pages->addWidget(new VesselDetailPage(vessels, installation, connection, this));
    } else {
        m_vesselList = new VesselListWidget(vessels, connection, installation, this);
        m_pages->addWidget(m_vesselList);
    }

    // One entry per registered module. Adding a module changes nothing here.
    for (IModule* module : modules.modules()) {
        m_sections->addItem(module->icon(), module->displayName());

        // Remember which entry is this module's, so its badge can be
        // rewritten and the attention list's drill-down can find its page.
        m_moduleSections.insert(module, m_sections->count() - 1);
        m_modules.append(module);

        QWidget* screen = module->createMainWidget(this);
        m_pages->addWidget(screen);

        // The one piece of direct wiring the spec sanctions: remember the
        // certificates screen so the vessel selector can rescope it.
        if (auto* certificates = qobject_cast<CertificateListWidget*>(screen)) {
            m_certificates = certificates;

            // The badge follows anything that could have changed the count.
            connect(certificates, &CertificateListWidget::certificatesChanged, this,
                    &MainWindow::refreshAlertBadges);
        }
    }

    // "Settings" is fixed too, and last: it is core rather than a module, and
    // it is a utility screen rather than somewhere work happens. Visible in
    // both installation modes — role-based access is layered on at the end of
    // the project, not designed around now (CLAUDE.md §11).
    m_sections->addItem(tr("Settings"));
    m_settingsIndex = m_sections->count() - 1;
    m_settingsPage =
        new SettingsPage(appSettings, vessels, connection, installation, dataFolder,
                         modules.modules(), this);
    m_pages->addWidget(m_settingsPage);

    connect(m_sections, &QComboBox::currentIndexChanged, this, &MainWindow::sectionChanged);
    m_sections->setCurrentIndex(0);

    // The header row, left to right as §2.2 draws it.
    auto* header       = new QWidget(this);
    auto* headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(6, 4, 6, 4);
    headerLayout->addWidget(m_sections);

    // CLAUDE.md §3: at the office only. Which sections then show it is
    // sectionChanged()'s business.
    if (installation.mode() == InstallationMode::Office) {
        buildVesselSelector(header, headerLayout);
    }

    headerLayout->addStretch(1);

    m_attention = new AttentionLine(header);
    connect(m_attention, &AttentionLine::viewRequested, this, &MainWindow::showAttentionFor);
    headerLayout->addWidget(m_attention);

    // Where a module's own header widget goes (§2.2). An empty holder, so
    // the row's shape does not jump when a section without one is chosen.
    m_moduleHeaderArea = new QWidget(header);
    m_moduleHeaderArea->setObjectName(QStringLiteral("moduleHeaderArea"));
    auto* moduleHeaderLayout = new QHBoxLayout(m_moduleHeaderArea);
    moduleHeaderLayout->setContentsMargins(0, 0, 0, 0);
    headerLayout->addWidget(m_moduleHeaderArea);

    for (IModule* module : modules.modules()) {
        // Made once, here, rather than when its section is chosen: a search
        // box rebuilt on every switch would lose what was typed in it.
        QWidget* contributed = module->createHeaderWidget(m_moduleHeaderArea);
        if (contributed == nullptr) {
            continue; // most modules have nothing to add, and say so by default
        }
        moduleHeaderLayout->addWidget(contributed);
        contributed->hide();
        m_moduleHeaders.insert(module, contributed);
    }

    auto* wrapper       = new QWidget(this);
    auto* wrapperLayout = new QVBoxLayout(wrapper);
    wrapperLayout->setContentsMargins(0, 0, 0, 0);
    wrapperLayout->addWidget(header);
    // §2.1: the screen gets everything under the header — no column of four
    // words taking width from it for the whole session.
    wrapperLayout->addWidget(m_pages, 1);
    setCentralWidget(wrapper);
}

void MainWindow::sectionChanged(int index)
{
    if (index < 0) {
        return;
    }
    m_pages->setCurrentIndex(index);

    // Which module, if any, this section belongs to.
    IModule* current = nullptr;
    for (auto it = m_moduleSections.constBegin(); it != m_moduleSections.constEnd(); ++it) {
        if (it.value() == index) {
            current = it.key();
            break;
        }
    }

    // §2.2: the vessel selector only for a section that uses it. Vessels and
    // Settings are not modules and are not per-vessel, so they do not show
    // it either; a module says so for itself through IModule, which is what
    // keeps this from being a list of module names in the shell.
    const bool usesVessel = current != nullptr && current->usesVesselSelector();
    if (m_vesselBar != nullptr) {
        m_vesselBar->setVisible(usesVessel);
    }

    // And the current module's own header widget, one at a time.
    for (auto it = m_moduleHeaders.constBegin(); it != m_moduleHeaders.constEnd(); ++it) {
        it.value()->setVisible(it.key() == current);
    }
}

void MainWindow::refreshAlertBadges()
{
    // One sweep for both: the count on each section and the attention line
    // come from the same answers, so they cannot disagree (§2.2). Called
    // after anything that could change a count, which is what makes the line
    // "always current" rather than a start-up snapshot.
    const AttentionCounts::Totals totals = AttentionCounts::sweep(m_modules);

    for (auto it = m_moduleSections.constBegin(); it != m_moduleSections.constEnd(); ++it) {
        const int total = totals.perModule.value(it.key(), 0);
        // Zero stays plain: no "(0)" hanging off a healthy fleet.
        m_sections->setItemText(it.value(),
                                total > 0 ? tr("%1 (%2)")
                                                .arg(it.key()->displayName())
                                                .arg(total)
                                          : it.key()->displayName());
    }

    if (m_attention != nullptr) {
        m_attention->setEntries(totals.entries, totals.phrases);
    }
}

void MainWindow::showAttentionFor(IModule* module, const QString& vesselId)
{
    const int index = m_moduleSections.value(module, -1);
    if (index < 0) {
        return;
    }

    // Set the filter before switching vessels, so only one reload() happens
    // instead of one for the vessel switch and a second for the filter.
    // Which filter, for which module, is AttentionNavigation's to know.
    AttentionNavigation::showWhatNeedsAttention(m_pages->widget(index), vesselId);

    // No selector at all in VESSEL mode — there is only ever one vessel, and
    // the widget above is already scoped to it.
    if (m_vesselBar != nullptr) {
        m_vesselBar->select(vesselId);
    }

    m_sections->setCurrentIndex(index);
}

void MainWindow::buildVesselSelector(QWidget* header, QHBoxLayout* headerLayout)
{
    m_vesselBar = new VesselSelectorBar(*m_vesselRepository, header);
    headerLayout->addWidget(m_vesselBar);

    connect(m_vesselBar, &VesselSelectorBar::vesselChanged, this,
            [this](const QString& vesselId) {
                // The one piece of direct wiring the spec sanctions
                // (certificate-crud-spec §3)...
                if (m_certificates != nullptr) {
                    m_certificates->setVesselId(vesselId);
                }
                // ...and every module, which is how a screen other than the
                // certificate list hears about it without the shell knowing
                // its type (document-management-spec.md §3.1).
                announceSelectedVessel(vesselId);
            });

    // The fleet can change while the application is running, and the
    // selector has to hear about it — the defect in certificate-crud-spec
    // §8.1 was that nothing told it.
    if (m_vesselList != nullptr) {
        connect(m_vesselList, &VesselListWidget::vesselsChanged, m_vesselBar,
                &VesselSelectorBar::refresh);
    }

    // The bar read the fleet while it was being built, before the connection
    // above existed, so the first state is announced here — a module whose
    // screen depends on the vessel is told once at start-up either way (§3.1).
    announceSelectedVessel(m_vesselBar->selectedVesselId());
}

void MainWindow::announceSelectedVessel(const QString& vesselId)
{
    // Every module, not the ones that look as though they need it: IModule's
    // default does nothing, so a module that does not care costs one call
    // through a vtable and notices nothing (§3.1).
    for (IModule* module : m_modules) {
        if (module != nullptr) {
            module->setSelectedVessel(vesselId);
        }
    }
}
