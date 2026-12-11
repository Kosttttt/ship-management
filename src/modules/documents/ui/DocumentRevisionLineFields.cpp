#include "modules/documents/ui/DocumentRevisionLineFields.h"

#include <QComboBox>
#include <QDate>
#include "widgets/HouseDateEdit.h"

#include <QDateEdit>
#include <QFormLayout>

DocumentRevisionLineFields::DocumentRevisionLineFields(const QList<LookupItem>& changeTypes,
                                                       QWidget*                 parent)
    : QWidget(parent)
{
    m_changeType = new QComboBox(this);
    m_changeType->setObjectName(QStringLiteral("publishChangeTypeCombo"));

    // **An unchosen first entry, not the first change type.** The change type
    // is required (§2), and a combo that starts on "Content" would be a
    // dialog that answers the question for whoever opened it — every revision
    // would read "Content" whether or not anybody looked.
    m_changeType->addItem(tr("Choose…"), QString());
    for (const LookupItem& type : changeTypes) {
        m_changeType->addItem(type.name, type.id);
    }

    m_effective = new QDateEdit(this);
    m_effective->setObjectName(QStringLiteral("publishEffectiveDateEdit"));
    m_effective->setCalendarPopup(true);
    HouseDateEdit::apply(m_effective);
    // Today, which is what a revision issued now takes effect on. **No upper
    // bound**: §3.2 allows a future date, which is how an office issues a
    // revision ahead of the day it applies.
    m_effective->setDate(QDate::currentDate());

    auto* layout = new QFormLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addRow(tr("Change type:"), m_changeType);
    layout->addRow(tr("Effective date:"), m_effective);

    connect(m_changeType, &QComboBox::currentIndexChanged, this,
            [this] { emit changed(); });
    connect(m_effective, &QDateEdit::dateChanged, this, [this] { emit changed(); });
}

DocumentRevisionControl DocumentRevisionLineFields::control() const
{
    DocumentRevisionControl control;
    control.changeTypeId  = m_changeType->currentData().toString();
    control.effectiveDate = m_effective->date();
    return control;
}
