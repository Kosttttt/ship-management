#pragma once

#include "modules/documents/domain/DocumentSpace.h"

#include <QDialog>
#include <QString>

class QLineEdit;
class QPushButton;
class QRadioButton;

// **New document** — one dialog that explains the three kinds
// (documents-polish-before-import-spec.md §4).
//
// Before this there were three bare menu items — New manual, New collection,
// New file — and nothing anywhere said what the difference was. The
// difference is not cosmetic: a Manual publishes as one revision and a
// Collection publishes page by page, which is a decision about how the
// document will be controlled for the rest of its life, taken at the moment
// somebody knows least about it.
//
// So the explanation is in the dialog, beside each choice, where §4 asks for
// it: "shown in the dialog, not in a tooltip". The sentences come from
// DocumentWords, with the rest of the module's words.
//
// The three menu items stay, for somebody who already knows what they want.
// They open this dialog with that kind already chosen, so the explanation is
// still there to be read and the path is one click shorter for those who do
// not need it.
class DocumentNewDialog : public QDialog
{
    Q_OBJECT

public:
    // `where` is the folder's name, for the heading — "New document in
    // 'Shipboard manuals'". Empty for the top level of a library.
    //
    // `preselected` is the kind a menu item chose; SpaceKind::Unset leaves
    // nothing chosen, which is what New document… itself opens with.
    DocumentNewDialog(const QString& where, SpaceKind preselected, QWidget* parent);

    SpaceKind kind() const;

    // Trimmed, as everything stored here is.
    QString title() const;

    // §4: optional. Empty when nothing was typed.
    QString documentNumber() const;

private:
    void updateCreateButton();

    QRadioButton* m_manual     = nullptr;
    QRadioButton* m_collection = nullptr;
    QRadioButton* m_file       = nullptr;
    QLineEdit*    m_title      = nullptr;
    QLineEdit*    m_number     = nullptr;
    QPushButton*  m_create     = nullptr;
};
