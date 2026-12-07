#include "app/VesselTypeSettings.h"

#include "core/InstallationContext.h"
#include "widgets/LookupListEditor.h"

#include <QFont>
#include <QGroupBox>
#include <QLabel>
#include <QVBoxLayout>

VesselTypeSettings::VesselTypeSettings(QSqlDatabase&              database,
                                       const InstallationContext& installation,
                                       QWidget*                   parent)
    : QWidget(parent)
    , m_lookups(database, installation)
{
    setObjectName(QStringLiteral("vesselTypeSettings"));

    // §4: office only. On a vessel installation the list is shown and cannot
    // be changed — the repository refuses the write as well, so the greyed
    // buttons are a courtesy and not the rule.
    const bool isOffice = installation.mode() == InstallationMode::Office;

    auto* heading     = new QLabel(tr("Vessel types"), this);
    QFont headingFont = heading->font();
    headingFont.setBold(true);
    heading->setFont(headingFont);

    auto* explanation =
        new QLabel(isOffice
                       ? tr("The types a vessel can be, and the types a document can be "
                            "issued to. Retiring a type keeps it on every vessel and "
                            "document that already names it and stops it being offered "
                            "for a new choice.")
                       : tr("The types a vessel can be, and the types a document can be "
                            "issued to. Kept at the office and read-only on board."),
                   this);
    explanation->setObjectName(QStringLiteral("vesselTypeExplanation"));
    explanation->setWordWrap(true);
    explanation->setEnabled(false); // renders as secondary text

    auto* group       = new QGroupBox(tr("Vessel types"), this);
    auto* groupLayout = new QVBoxLayout(group);
    m_editor = new LookupListEditor(m_lookups, LookupList::vesselType(), tr("vessel type"),
                                    isOffice, group);
    groupLayout->addWidget(m_editor);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(heading);
    layout->addWidget(explanation);
    layout->addWidget(group);
}

void VesselTypeSettings::reload()
{
    // The editor is the only thing here that holds state, and it reads the
    // list itself when it is told to.
    m_editor->reload();
}
