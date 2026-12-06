#pragma once

#include "modules/documents/domain/DocumentControl.h"

#include <QSortFilterProxyModel>
#include <QString>

// The register's filter row and its sorting
// (document-control-register-spec.md §3.7): "Sortable by any column; a filter
// row for Kind, Owner, Status, 'Review due', and a text box matching number
// and title."
//
// A proxy rather than re-reading the database for each filter: the register
// is one repository read (§8), and narrowing it down is a question about rows
// already in hand.
class DocumentRegisterFilter : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    explicit DocumentRegisterFilter(QObject* parent = nullptr);

    // Each empty string means "any", which is what the first entry of each
    // drop-down stands for.
    void setKind(const QString& kind);
    void setOwner(const QString& owner);
    void setStatus(const QString& status);

    // §3.7's "Review due": everything, or only what is due soon or overdue,
    // or only what is overdue. `All` is the unfiltered state.
    enum class ReviewFilter { All, DueOrOverdue, Overdue };
    void setReview(ReviewFilter review);

    // §3.7: "a text box matching number and title" — those two columns and
    // not the rest, so typing "deck" does not match every document the deck
    // department owns.
    void setText(const QString& text);

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override;

private:
    QString      m_kind;
    QString      m_owner;
    QString      m_status;
    QString      m_text;
    ReviewFilter m_review = ReviewFilter::All;
};
