#include "modules/documents/ui/DocumentPropertiesDialog.h"

#include "modules/documents/domain/DocumentWords.h"
#include "modules/documents/ui/DocumentWidgetState.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QRadioButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {

// A list of tick boxes, which is what §3.1 draws for the vessel types and the
// named vessels. A QListWidget with checkable rows rather than a column of
// QCheckBoxes: the fleet is as long as it is, and a list scrolls.
QListWidget* tickList(QWidget* parent, const QString& name)
{
    auto* list = new QListWidget(parent);
    list->setObjectName(name);
    list->setSelectionMode(QAbstractItemView::NoSelection);
    list->setMaximumHeight(130);
    return list;
}

void addTick(QListWidget* list, const QString& id, const QString& text, bool ticked)
{
    auto* row = new QListWidgetItem(text, list);
    row->setData(Qt::UserRole, id);
    row->setCheckState(ticked ? Qt::Checked : Qt::Unchecked);
}

QStringList tickedIds(const QListWidget* list)
{
    QStringList ids;
    for (int row = 0; row < list->count(); ++row) {
        if (list->item(row)->checkState() == Qt::Checked) {
            ids.append(list->item(row)->data(Qt::UserRole).toString());
        }
    }
    return ids;
}

} // namespace

DocumentPropertiesDialog::DocumentPropertiesDialog(
    const DocumentSpace& document, const DocumentControlWrites::Properties& current,
    const QList<LookupItem>& departments, const QList<LookupItem>& vesselTypes,
    const QList<Vessel>& vessels, bool editable, QWidget* parent)
    : QDialog(parent)
    , m_showAppliesTo(!document.isVesselSpace())
{
    setWindowTitle(tr("Properties — %1").arg(document.name));
    setObjectName(QStringLiteral("documentPropertiesDialog"));
    setModal(true);

    m_number = new QLineEdit(current.documentNumber, this);
    m_number->setObjectName(QStringLiteral("documentNumberEdit"));
    // §2: free text, stored as typed. No validator and no uniqueness check —
    // the company's scheme is inconsistent, and a program that refused a
    // number the office actually uses is a program the office works around.
    m_number->setPlaceholderText(tr("As the company writes it, e.g. SMS-DM-02"));

    m_owner = new QComboBox(this);
    m_owner->setObjectName(QStringLiteral("ownerDepartmentCombo"));
    m_owner->addItem(tr("Not set"), QString());
    for (const LookupItem& department : departments) {
        m_owner->addItem(department.name, department.id);
    }
    // A department that has since been retired is still this document's
    // owner, so it is added back on its own rather than dropped (§4).
    if (!current.ownerDepartmentId.isEmpty()
        && m_owner->findData(current.ownerDepartmentId) < 0) {
        m_owner->addItem(tr("(retired)"), current.ownerDepartmentId);
    }
    m_owner->setCurrentIndex(qMax(0, m_owner->findData(current.ownerDepartmentId)));

    m_interval = new QSpinBox(this);
    m_interval->setObjectName(QStringLiteral("reviewIntervalSpin"));
    m_interval->setRange(0, 240);
    m_interval->setValue(current.reviewIntervalMonths);
    // §3.6: empty means no periodic review, which is the honest answer for a
    // drawing. A spin box has no empty, so 0 is given the words instead.
    m_interval->setSpecialValueText(tr("No periodic review"));
    m_interval->setSuffix(tr(" months"));

    auto* form = new QFormLayout;
    form->addRow(tr("Document number:"), m_number);
    form->addRow(tr("Title:"), new QLabel(document.name, this));
    form->addRow(tr("Kind:"), new QLabel(DocumentWords::kindCapitalised(document.kind), this));
    form->addRow(tr("Owner department:"), m_owner);
    form->addRow(tr("Review every:"), m_interval);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);

    if (m_showAppliesTo) {
        layout->addWidget(buildAppliesTo(current, vesselTypes, vessels));
    } else {
        auto* note = new QLabel(
            tr("This document is in a vessel's own library, so it applies to that vessel."),
            this);
        note->setObjectName(QStringLiteral("appliesToVesselNote"));
        note->setWordWrap(true);
        layout->addWidget(note);
    }

    auto* buttons = new QDialogButtonBox(
        editable ? (QDialogButtonBox::Save | QDialogButtonBox::Cancel) : QDialogButtonBox::Close,
        this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);

    if (!editable) {
        // Everything readable, nothing changeable — the same rule as editing
        // the document (§3.1), and the repository refuses a save in any case.
        m_number->setReadOnly(true);
        m_owner->setEnabled(false);
        m_interval->setEnabled(false);
        if (m_showAppliesTo) {
            m_all->setEnabled(false);
            m_types->setEnabled(false);
            m_vessels->setEnabled(false);
            m_typeList->setEnabled(false);
            m_vesselList->setEnabled(false);
        }
    }

    DocumentWidgetState::rememberSize(this, QStringLiteral("documentProperties"));
}

QGroupBox* DocumentPropertiesDialog::buildAppliesTo(
    const DocumentControlWrites::Properties& current, const QList<LookupItem>& vesselTypes,
    const QList<Vessel>& vessels)
{
    auto* box = new QGroupBox(tr("Applies to"), this);
    box->setObjectName(QStringLiteral("appliesToBox"));

    m_all     = new QRadioButton(tr("All vessels"), box);
    m_types   = new QRadioButton(tr("Vessel types"), box);
    m_vessels = new QRadioButton(tr("Vessels"), box);
    m_all->setObjectName(QStringLiteral("appliesToAllRadio"));
    m_types->setObjectName(QStringLiteral("appliesToTypesRadio"));
    m_vessels->setObjectName(QStringLiteral("appliesToVesselsRadio"));

    m_typeList   = tickList(box, QStringLiteral("appliesToTypeList"));
    m_vesselList = tickList(box, QStringLiteral("appliesToVesselList"));

    for (const LookupItem& type : vesselTypes) {
        addTick(m_typeList, type.id, type.name, current.typeIds.contains(type.id));
    }
    for (const Vessel& vessel : vessels) {
        addTick(m_vesselList, vessel.id, vessel.name, current.vesselIds.contains(vessel.id));
    }

    // §5: a vessel with no type matches only "All" and "named", so the hint
    // lists them — otherwise somebody ticks "Bulk carrier" and a bulk carrier
    // whose record is incomplete quietly does not get the manual.
    QStringList untyped;
    for (const Vessel& vessel : vessels) {
        if (vessel.vesselTypeId.isEmpty()) {
            untyped.append(vessel.name);
        }
    }
    auto* hint = new QLabel(
        untyped.isEmpty()
            ? tr("Every vessel has a type set.")
            : tr("No vessel type is set for: %1. Those vessels match 'All vessels' and "
                 "'Vessels' only — set their type on the vessel record.")
                  .arg(untyped.join(QStringLiteral(", "))),
        box);
    hint->setObjectName(QStringLiteral("appliesToUntypedHint"));
    hint->setWordWrap(true);

    auto* boxLayout = new QVBoxLayout(box);
    boxLayout->addWidget(m_all);
    boxLayout->addWidget(m_types);
    boxLayout->addWidget(m_typeList);
    boxLayout->addWidget(m_vessels);
    boxLayout->addWidget(m_vesselList);
    boxLayout->addWidget(hint);

    switch (current.appliesTo) {
    case AppliesTo::Types:
        m_types->setChecked(true);
        break;
    case AppliesTo::Vessels:
        m_vessels->setChecked(true);
        break;
    case AppliesTo::All:
        m_all->setChecked(true);
        break;
    }

    connect(m_all, &QRadioButton::toggled, this,
            &DocumentPropertiesDialog::updateAppliesToState);
    connect(m_types, &QRadioButton::toggled, this,
            &DocumentPropertiesDialog::updateAppliesToState);
    connect(m_vessels, &QRadioButton::toggled, this,
            &DocumentPropertiesDialog::updateAppliesToState);
    updateAppliesToState();
    return box;
}

void DocumentPropertiesDialog::updateAppliesToState()
{
    // The list that does not apply is greyed rather than hidden, so the
    // dialog does not change height as somebody tries the three choices.
    m_typeList->setEnabled(m_types->isChecked());
    m_vesselList->setEnabled(m_vessels->isChecked());
}

DocumentControlWrites::Properties DocumentPropertiesDialog::properties() const
{
    DocumentControlWrites::Properties properties;
    properties.documentNumber       = m_number->text().trimmed();
    properties.ownerDepartmentId    = m_owner->currentData().toString();
    properties.reviewIntervalMonths = m_interval->value();

    if (!m_showAppliesTo) {
        // A vessel library document: All, which DocumentControlWrites holds it
        // at anyway (§3.1).
        return properties;
    }

    properties.appliesTo = m_types->isChecked()  ? AppliesTo::Types
                           : m_vessels->isChecked() ? AppliesTo::Vessels
                                                    : AppliesTo::All;
    properties.typeIds   = tickedIds(m_typeList);
    properties.vesselIds = tickedIds(m_vesselList);
    return properties;
}
