#pragma once

#include "core/LookupItem.h"
#include "modules/documents/domain/DocumentControl.h"

#include <QList>
#include <QWidget>

class QComboBox;
class QDateEdit;

// The two fields every publish dialog gained
// (document-control-register-spec.md §3.2): **Change type**, required, and
// **Effective date**, defaulting to today and allowed to be in the future.
//
// One widget rather than two fields written out three times. Three dialogs
// publish a revision — a Collection page, a whole manual, a File document —
// and §3.2 asks all three for the same two answers. Three copies would be
// three places for the "required" rule to be got slightly differently, and
// the service would then refuse a publish the dialog had allowed.
//
// It reports what was chosen and nothing else: the publishers decide whether
// it is enough (§8), and this asks them through
// DocumentRevisionControl::isComplete() rather than keeping its own opinion.
class DocumentRevisionLineFields : public QWidget
{
    Q_OBJECT

public:
    // `changeTypes` is the DOCUMENT_CHANGE_TYPE list, already without its
    // retired entries — a retired change type stays on the revisions that
    // name it and is not offered for a new one (§4).
    DocumentRevisionLineFields(const QList<LookupItem>& changeTypes, QWidget* parent = nullptr);

    DocumentRevisionControl control() const;

    // True once both fields are answered, which is what enables Publish.
    bool isComplete() const { return control().isComplete(); }

signals:
    // So the dialog holding this can grey Publish until it is answered.
    void changed();

private:
    QComboBox* m_changeType = nullptr;
    QDateEdit* m_effective  = nullptr;
};
