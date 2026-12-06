#include "modules/documents/ui/DocumentRegisterFilter.h"

#include "modules/documents/ui/DocumentRegisterModel.h"

DocumentRegisterFilter::DocumentRegisterFilter(QObject* parent)
    : QSortFilterProxyModel(parent)
{
    // The model answers SortRole with something that sorts properly — a date
    // as a date, a revision as a number — so sorting the Rev column does not
    // put Rev 10 before Rev 2.
    setSortRole(DocumentRegisterModel::SortRole);
    setSortCaseSensitivity(Qt::CaseInsensitive);
}

void DocumentRegisterFilter::setKind(const QString& kind)
{
    beginFilterChange();
    m_kind = kind;
    endFilterChange();
}

void DocumentRegisterFilter::setOwner(const QString& owner)
{
    beginFilterChange();
    m_owner = owner;
    endFilterChange();
}

void DocumentRegisterFilter::setStatus(const QString& status)
{
    beginFilterChange();
    m_status = status;
    endFilterChange();
}

void DocumentRegisterFilter::setReview(ReviewFilter review)
{
    beginFilterChange();
    m_review = review;
    endFilterChange();
}

void DocumentRegisterFilter::setText(const QString& text)
{
    beginFilterChange();
    m_text = text.trimmed();
    endFilterChange();
}

bool DocumentRegisterFilter::filterAcceptsRow(int                sourceRow,
                                              const QModelIndex& sourceParent) const
{
    const QAbstractItemModel* source = sourceModel();
    const QModelIndex         first  = source->index(sourceRow, 0, sourceParent);

    if (!m_kind.isEmpty()
        && source->data(first, DocumentRegisterModel::KindRole).toString() != m_kind) {
        return false;
    }
    if (!m_owner.isEmpty()
        && source->data(first, DocumentRegisterModel::OwnerRole).toString() != m_owner) {
        return false;
    }
    if (!m_status.isEmpty()
        && source->data(first, DocumentRegisterModel::StatusRole).toString() != m_status) {
        return false;
    }

    if (m_review != ReviewFilter::All) {
        const auto urgency = static_cast<ReviewUrgency>(
            source->data(first, DocumentRegisterModel::ReviewDueRole).toInt());
        const bool overdue  = urgency == ReviewUrgency::Overdue;
        const bool dueSoon  = urgency == ReviewUrgency::DueSoon;
        const bool accepted = m_review == ReviewFilter::Overdue ? overdue : (overdue || dueSoon);
        if (!accepted) {
            return false;
        }
    }

    if (m_text.isEmpty()) {
        return true;
    }

    // §3.7: the number and the title, and nothing else.
    const QString number =
        source->data(source->index(sourceRow, DocumentRegisterModel::Number, sourceParent))
            .toString();
    const QString title =
        source->data(source->index(sourceRow, DocumentRegisterModel::Title, sourceParent))
            .toString();
    return number.contains(m_text, Qt::CaseInsensitive)
           || title.contains(m_text, Qt::CaseInsensitive);
}
