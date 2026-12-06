#include "modules/documents/ui/DocumentWidgetState.h"

#include <QEvent>
#include <QObject>
#include <QScreen>
#include <QSettings>
#include <QSplitter>
#include <QWidget>

#include <memory>

namespace {

QString g_settingsFileOverride;

// A plain default-constructed QSettings already lands in the right per-user
// place, because main() sets the organisation and application names — the
// same arrangement TableHeaderSettings relies on. The override exists only
// so a test never writes to it.
QSettings* openSettings(QObject* parent)
{
    if (!g_settingsFileOverride.isEmpty()) {
        return new QSettings(g_settingsFileOverride, QSettings::IniFormat, parent);
    }
    return new QSettings(parent);
}

QString splitterKey(const QString& key)
{
    return QStringLiteral("documents/splitter/%1").arg(key);
}

QString sizeKey(const QString& key)
{
    return QStringLiteral("documents/dialogSize/%1").arg(key);
}

// Saves a dialog's size whenever it changes, without the dialog having to
// know. A filter rather than a subclass, because §2.4 applies to five
// dialogs that have nothing else in common.
class SizeKeeper : public QObject
{
public:
    SizeKeeper(QWidget* dialog, const QString& key)
        : QObject(dialog)
        , m_dialog(dialog)
        , m_key(key)
    {
        dialog->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        // On resize, and again when the dialog goes away: a resize on a
        // window that is not on screen yet posts its event rather than
        // sending it, so closing is the moment the size is certainly final.
        const bool worthSaving = event->type() == QEvent::Resize
                                 || event->type() == QEvent::Close
                                 || event->type() == QEvent::Hide;
        if (watched == m_dialog && worthSaving) {
            QSettings* settings = openSettings(this);
            settings->setValue(sizeKey(m_key), m_dialog->size());
            delete settings; // written now, so a force-quit keeps today's size
        }
        return QObject::eventFilter(watched, event);
    }

private:
    QWidget* m_dialog = nullptr;
    QString  m_key;
};

} // namespace

bool DocumentWidgetState::foldedState(const QString& key, bool defaultFolded)
{
    std::unique_ptr<QSettings> settings(openSettings(nullptr));
    return settings->value(QStringLiteral("documents/fold/") + key, defaultFolded).toBool();
}

void DocumentWidgetState::setFoldedState(const QString& key, bool folded)
{
    std::unique_ptr<QSettings> settings(openSettings(nullptr));
    settings->setValue(QStringLiteral("documents/fold/") + key, folded);
}

bool DocumentWidgetState::tickedState(const QString& key, bool defaultTicked)
{
    std::unique_ptr<QSettings> settings(openSettings(nullptr));
    return settings->value(QStringLiteral("documents/ticked/") + key, defaultTicked).toBool();
}

void DocumentWidgetState::setTickedState(const QString& key, bool ticked)
{
    std::unique_ptr<QSettings> settings(openSettings(nullptr));
    settings->setValue(QStringLiteral("documents/ticked/") + key, ticked);
}

void DocumentWidgetState::setSettingsFileOverride(const QString& filePath)
{
    g_settingsFileOverride = filePath;
}

QString DocumentWidgetState::settingsFileOverride()
{
    return g_settingsFileOverride;
}

void DocumentWidgetState::remember(QSplitter* splitter, const QString& key)
{
    if (splitter == nullptr) {
        return;
    }

    QSettings* settings = openSettings(splitter);
    const QByteArray saved = settings->value(splitterKey(key)).toByteArray();
    if (!saved.isEmpty()) {
        splitter->restoreState(saved);
    }

    // Connected after restoring, not before: connecting first would have the
    // restore itself fire splitterMoved and write a half-applied state
    // straight back — the mistake TableHeaderSettings documents.
    QObject::connect(splitter, &QSplitter::splitterMoved, splitter,
                     [splitter, key, settings] {
                         settings->setValue(splitterKey(key), splitter->saveState());
                     });
}

void DocumentWidgetState::rememberSize(QWidget* dialog, const QString& key,
                                       double fallbackShare)
{
    if (dialog == nullptr) {
        return;
    }

    QSettings* settings = openSettings(dialog);
    const QSize saved   = settings->value(sizeKey(key)).toSize();
    delete settings;

    if (saved.isValid() && saved.width() > 200 && saved.height() > 150) {
        dialog->resize(saved);
    } else {
        // §2.4: about 70% of the window it belongs to the first time, which
        // is far more of the screen than Qt's own guess at a dialog's size.
        // The window, not the screen: a dialog larger than the window it came
        // out of looks like a mistake.
        QWidget* reference = dialog->parentWidget() == nullptr
                                 ? nullptr
                                 : dialog->parentWidget()->window();
        const QSize available = reference != nullptr && reference->width() > 400
                                    ? reference->size()
                                    : (dialog->screen() != nullptr
                                           ? dialog->screen()->availableSize()
                                           : QSize(1100, 720));
        dialog->resize(static_cast<int>(available.width() * fallbackShare),
                       static_cast<int>(available.height() * fallbackShare));
    }

    new SizeKeeper(dialog, key); // owned by the dialog
}

void DocumentWidgetState::forgetSplitter(const QString& key)
{
    std::unique_ptr<QSettings> settings(openSettings(nullptr));
    settings->remove(splitterKey(key));
}
