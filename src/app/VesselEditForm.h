#pragma once

#include "core/LookupItem.h"
#include "core/Vessel.h"

#include <QList>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QSpinBox;

// The six vessel fields, as a plain widget rather than a dialog
// (vessel-crud-spec §4).
//
// It is a QWidget precisely so it can be used twice: wrapped in a dialog for
// the OFFICE list, and embedded directly in the VESSEL detail page. Defining
// the same six fields in two places would guarantee they drift apart.
class VesselEditForm : public QWidget
{
    Q_OBJECT

public:
    explicit VesselEditForm(QWidget* parent = nullptr);

    // Fills the fields. The id is remembered and handed back by vessel().
    void setVessel(const Vessel& vessel);

    // The vessel types offered by the **Vessel type** drop-down
    // (document-control-register-spec.md §4), as plain data rather than a
    // repository: a form is UI and holds no SQL (CLAUDE.md §4 rule 2), and a
    // form that needed a database could not be built in a test that has none.
    //
    // Until this is called the drop-down offers only "Not entered", which is
    // also the honest state of a list nobody has filled in. May be called
    // before or after setVessel() — either order ends with the right type
    // selected.
    void setVesselTypes(const QList<LookupItem>& types);

    // The current contents of the fields.
    Vessel vessel() const;

    bool isValid() const;

    void setFocusOnFirstField();

signals:
    // Emitted whenever isValid() may have changed, so a Save or OK button can
    // follow it without polling.
    void validityChanged(bool valid);

private:
    void updateImoFeedback();
    void announceValidity();

    // Refills the drop-down from m_types and leaves `selectedId` chosen,
    // adding a retired type back on its own when it is the one this vessel
    // already names (§4: retiring never takes a type off a vessel that has
    // it).
    void rebuildTypeChoices(const QString& selectedId);

    QLineEdit* m_nameEdit           = nullptr;
    QLineEdit* m_imoEdit            = nullptr;
    QLabel*    m_imoError           = nullptr;
    QLineEdit* m_callSignEdit       = nullptr;
    QSpinBox*  m_grossTonnageSpin   = nullptr;
    QLineEdit* m_portOfRegistryEdit = nullptr;
    QLineEdit* m_flagStateEdit      = nullptr;
    QComboBox* m_vesselTypeCombo    = nullptr;

    // The choices as last given. Kept so that setVessel() can rebuild the
    // drop-down without asking for them again.
    QList<LookupItem> m_types;

    QString m_id;   // carried through; never shown
};
