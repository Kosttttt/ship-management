#pragma once

#include "modules/certificates/service/CertificateListRows.h"

#include <QObject>

class QTableWidget;

// The columns of the certificate list (certificate-list-status-spec §3, as
// amended by certificate-attachment-addendum-spec §4 and §5, and by
// certificate-updates-spec.md §5):
//
// No. · Name · Issue Date · Status · Expiry Date · Survey From · Survey To ·
// Days Left · Document · Attached
//
// Issue Date left this screen at step 7, in favour of a "what needs attention"
// focus, and comes back here (§5) — placed next to Expiry Date rather than at
// the end, so the two dates that answer "what is this document, and when does
// it run out" sit together instead of being separated by status and survey.
//
// Document is last but one (addendum §4) and Attached is last
// (certificate-updates-spec.md §5, which asks for it "after the Document
// column"), so that nothing else had to be renumbered for either of them.
//
// Declared in this header rather than inside either .cpp, for the same reason
// CertificateListRow.h exists: this class writes the cells while
// CertificateListTableArea labels, sizes and sorts them, so a disagreement
// about which column is which would be silent (housekeeping-round-spec §3.1).
enum class CertificateColumn {
    ListNumber = 0,
    Name       = 1,
    IssueDate  = 2,
    Status     = 3,
    Expiry     = 4,
    SurveyFrom = 5,
    SurveyTo   = 6,
    DaysLeft   = 7,
    Attachment = 8,
    Attached   = 9
};

constexpr int kCertificateColumnCount = 10;

// Fills one row of the certificate list: which cell holds what, which item
// subclass each one is, and what the Document mark looks like.
//
// Split out of CertificateListWidget for its size (housekeeping-round-spec
// §3.1), along the same seam as CertificateListActions, CertificateIoActions
// and CertificateDeleteActions. Nothing is computed here: the row arrives
// already decided, including whether it has a document and when that document
// was attached (certificate-updates-spec.md §2) — which it used to ask the
// attachment service for itself, once per row.
//
// A QObject so Qt's parent-child ownership deletes it, like the action
// objects beside it on the same screen.
class CertificateRowRenderer : public QObject
{
    Q_OBJECT

public:
    explicit CertificateRowRenderer(QTableWidget& table, QObject* parent = nullptr);

    // Renders one already-computed row. The state is passed in rather than
    // recomputed so "today" is read exactly once per reload.
    void fillRow(int row, const CertificateListRows::Row& source);

private:
    QTableWidget& m_table;
};

