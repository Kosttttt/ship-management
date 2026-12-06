#include "modules/documents/ui/DocumentLibrarySelector.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QSignalBlocker>

namespace {

constexpr int kVesselIdRole = Qt::UserRole + 1;

} // namespace

DocumentLibrarySelector::DocumentLibrarySelector(DocumentLibraryScope& scope, QWidget* parent)
    : QWidget(parent)
    , m_scope(scope)
{
    m_libraries = new QComboBox(this);
    m_libraries->setObjectName(QStringLiteral("librarySelector"));

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 4);
    layout->addWidget(new QLabel(tr("Library"), this));
    layout->addWidget(m_libraries, 1);

    connect(m_libraries, &QComboBox::currentIndexChanged, this, [this](int) {
        emit libraryChanged(selectedVesselId());
    });

    reload();
}

void DocumentLibrarySelector::reload()
{
    const QString previous = selectedVesselId();

    if (!m_scope.libraries(&m_loaded)) {
        QMessageBox::warning(this, tr("Could not read the libraries"), m_scope.errorString());
        return;
    }

    // Blocked while rebuilding: otherwise clearing the box would announce
    // "no library chosen" and the tree would empty itself for an instant.
    {
        const QSignalBlocker blocker(m_libraries);
        m_libraries->clear();
        for (const DocumentLibrary& library : m_loaded) {
            m_libraries->addItem(library.name);
            m_libraries->setItemData(m_libraries->count() - 1, library.vesselId, kVesselIdRole);
        }
    }

    // The same library as before if it is still in the fleet; otherwise the
    // Company library, which is always first and always there.
    select(previous);
    if (selectedVesselId() != previous) {
        emit libraryChanged(selectedVesselId());
    }
}

QString DocumentLibrarySelector::selectedVesselId() const
{
    const int index = m_libraries->currentIndex();
    return index < 0 ? QString() : m_libraries->itemData(index, kVesselIdRole).toString();
}

QString DocumentLibrarySelector::selectedName() const
{
    return m_libraries->currentText();
}

void DocumentLibrarySelector::select(const QString& vesselId)
{
    for (int i = 0; i < m_libraries->count(); ++i) {
        if (m_libraries->itemData(i, kVesselIdRole).toString() == vesselId) {
            m_libraries->setCurrentIndex(i);
            return;
        }
    }
    if (m_libraries->count() > 0) {
        m_libraries->setCurrentIndex(0);
    }
}
