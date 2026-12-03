#include "app/VesselSelectorBar.h"

#include "core/Vessel.h"
#include "core/VesselRepository.h"

#include <QComboBox>
#include <QDebug>
#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>

VesselSelectorBar::VesselSelectorBar(VesselRepository& vessels, QWidget* parent)
    : QWidget(parent)
    , m_vessels(vessels)
{
    m_label = new QLabel(tr("Vessel: "), this);

    m_selector = new QComboBox(this);
    m_selector->setObjectName(QStringLiteral("vesselSelector"));
    m_selector->setMinimumWidth(260);
    m_selector->setPlaceholderText(tr("Select a vessel…"));

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_label);
    layout->addWidget(m_selector);

    connect(m_selector, &QComboBox::currentIndexChanged, this,
            [this](int index) {
                emit vesselChanged(index < 0 ? QString()
                                             : m_selector->itemData(index).toString());
            });

    refresh();
}

void VesselSelectorBar::refresh()
{
    const QString selectedId = m_selector->currentIndex() < 0
                                   ? QString()
                                   : m_selector->currentData().toString();

    QList<Vessel> fleet;
    if (!m_vessels.list(&fleet)) {
        qWarning() << "Could not populate the vessel selector:" << m_vessels.errorString();
        return;
    }

    int restoredIndex = -1;
    {
        // Rebuilding the entries would otherwise fire currentIndexChanged
        // several times and send the certificates screen through the prompt
        // state and back on every refresh.
        const QSignalBlocker blocker(m_selector);

        m_selector->clear();
        for (const Vessel& vessel : fleet) {
            m_selector->addItem(tr("%1 (%2)").arg(vessel.name, vessel.imoNumber), vessel.id);
        }

        // Nothing preselected when there was no selection (§3).
        restoredIndex = selectedId.isEmpty() ? -1 : m_selector->findData(selectedId);
        m_selector->setCurrentIndex(restoredIndex);
    }

    // Signals were blocked above, so the change is reported explicitly. This
    // also covers a selection that no longer exists.
    emit vesselChanged(restoredIndex < 0 ? QString() : selectedId);
}

void VesselSelectorBar::select(const QString& vesselId)
{
    const int index = m_selector->findData(vesselId);
    if (index >= 0) {
        m_selector->setCurrentIndex(index);
    }
}

QString VesselSelectorBar::selectedVesselId() const
{
    return m_selector->currentIndex() < 0 ? QString() : m_selector->currentData().toString();
}
