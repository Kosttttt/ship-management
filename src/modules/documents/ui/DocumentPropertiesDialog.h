#pragma once

#include "core/LookupItem.h"
#include "core/Vessel.h"
#include "modules/documents/data/DocumentControlWrites.h"
#include "modules/documents/domain/DocumentSpace.h"

#include <QDialog>
#include <QList>

class QCheckBox;
class QComboBox;
class QGroupBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QRadioButton;
class QSpinBox;

// **Properties…** for a Manual, Collection or File document
// (document-control-register-spec.md §3.1): its number, owner department,
// which vessels it applies to, and how often it is due for review.
//
// Reached from ⋯, from the right-click menu, and from a button in the middle
// column — three ways to one dialog, which is the rule step 3c set
// (documents-discoverability-spec.md §2).
//
// It collects; it does not save. DocumentControlWrites writes the row and its
// applies-to rows in one transaction, and refuses the write on a library this
// installation may only read — so a read-only dialog here is a courtesy and
// the repository is the rule (CLAUDE.md §3).
class DocumentPropertiesDialog : public QDialog
{
    Q_OBJECT

public:
    // `vessels` is the fleet, for §3.1's named-vessels list. Empty on a
    // vessel installation, which never shows the choice.
    //
    // `editable` false shows everything and saves nothing, so a crew member
    // can read a company manual's control data.
    DocumentPropertiesDialog(const DocumentSpace&                   document,
                             const DocumentControlWrites::Properties& current,
                             const QList<LookupItem>&               departments,
                             const QList<LookupItem>&               vesselTypes,
                             const QList<Vessel>&                   vessels, bool editable,
                             QWidget*                               parent = nullptr);

    // What was filled in, ready for DocumentControlWrites::saveProperties().
    DocumentControlWrites::Properties properties() const;

private:
    QGroupBox* buildAppliesTo(const DocumentControlWrites::Properties& current,
                              const QList<LookupItem>&                vesselTypes,
                              const QList<Vessel>&                    vessels);
    void updateAppliesToState();

    QLineEdit* m_number   = nullptr;
    QComboBox* m_owner    = nullptr;
    QSpinBox*  m_interval = nullptr;

    // §3.1: shown only for a Company library document. A vessel library
    // document applies to its own vessel by definition, so there is nothing
    // to ask.
    bool          m_showAppliesTo = false;
    QRadioButton* m_all           = nullptr;
    QRadioButton* m_types         = nullptr;
    QRadioButton* m_vessels       = nullptr;
    QListWidget*  m_typeList      = nullptr;
    QListWidget*  m_vesselList    = nullptr;
};
