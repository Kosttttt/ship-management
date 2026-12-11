#pragma once

#include "app/Migration.h"

#include <QIcon>
#include <QList>
#include <QString>

class QWidget;

// Feeds the sidebar alert badge from step 8. Only ever held as a pointer here,
// so a forward declaration is enough — the interface itself belongs to the
// step that first has something to report, not to this one.
class AlertProvider;

// A feature module, exactly as specified in CLAUDE.md §7. Registered at
// compile time in ModuleRegistry; there is no dynamic plugin loading.
//
// Adding a module must require zero changes to existing modules.
class IModule
{
public:
    virtual ~IModule() = default;

    virtual QString id() const          = 0;   // "certificates"
    virtual QString displayName() const = 0;   // shown in the sidebar
    virtual QIcon   icon() const        = 0;

    // The module's screen. The returned widget is owned by `parent`, through
    // Qt's usual parent-child ownership.
    virtual QWidget* createMainWidget(QWidget* parent) = 0;

    virtual QList<Migration>      migrations() const = 0;
    virtual QList<AlertProvider*> alertProviders()   = 0;

    // Called when the toolbar's vessel selection changes (OFFICE mode), and
    // once at start-up. Default: nothing.
    //
    // **Non-pure on purpose** (document-management-spec.md §3.1). Without it,
    // the shell has to find a module's screen by its concrete type to rescope
    // it — which is what MainWindow does for the certificate list today — and
    // every new module whose screen depends on the vessel would mean another
    // qobject_cast in app/ naming another module's widget. CLAUDE.md §7 says
    // adding a module must require zero changes to existing modules, and a
    // shell that has to learn each one's type is not that.
    //
    // A module whose screen does not care about the vessel — and there will be
    // such modules — overrides nothing and notices no difference.
    virtual void setSelectedVessel(const QString& vesselId) { Q_UNUSED(vesselId) }

    // Whether the shell shows the vessel selector while this module's screen
    // is the one on display (documents-layout-spec.md §2.2).
    //
    // **Non-pure, and true by default**, for the same reason as
    // setSelectedVessel() above: the two modules that exist must not have to
    // be edited because a third one arrived. Certificates is per-vessel and
    // says nothing; Documents returns false, because its spaces already say
    // which vessel a page belongs to and a second, contradicting selector
    // above them would be a question nobody asked.
    virtual bool usesVesselSelector() const { return true; }

    // A widget this module contributes to the top-right of the window's
    // header, shown only while its screen is the current one
    // (documents-layout-spec.md §2.2). Owned by `parent`, like
    // createMainWidget()'s.
    //
    // **Non-pure, and nullptr by default.** Documents returns its search box,
    // which belongs at the top of the window rather than inside the screen;
    // Certificates returns nothing and is not changed (CLAUDE.md §7).
    virtual QWidget* createHeaderWidget(QWidget* parent)
    {
        Q_UNUSED(parent)
        return nullptr;
    }

    // **A tab this module contributes to the Settings screen**
    // (documents-editor-fixes-spec.md §3.5), titled with displayName().
    // Owned by `parent`, like the two above.
    //
    // The settings a module owns were kept inside the module on purpose:
    // §4 of document-control-register-spec.md put Documents' two short
    // lists behind its own ⋯ menu so that adding a module needed no
    // change in the shell (CLAUDE.md §7). The developer then looked for
    // them in Settings, beside the vessel types, and did not find them —
    // reasonably, since that is where settings are. This keeps the rule
    // and fixes the problem: Settings asks every module whether it has a
    // page, and a module that has none is not changed and is not named
    // anywhere in the shell.
    //
    // **Non-pure, and nullptr by default**, so Certificates needs no
    // edit at all.
    virtual QWidget* createSettingsPage(QWidget* parent)
    {
        Q_UNUSED(parent)
        return nullptr;
    }
};
