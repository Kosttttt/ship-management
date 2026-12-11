#include "modules/documents/ui/DocumentRegisterModel.h"

#include "core/HouseDate.h"

#include "modules/documents/domain/DocumentRevisionLine.h"
#include "modules/documents/domain/DocumentWords.h"

#include <QBrush>
#include <QColor>

namespace {

// What a column shows when there is nothing to show. An em dash rather than a
// blank, because §3.2 says the revisions published before this step read as
// "—" and a blank cell reads as a column that failed to load.
const QString kNothing = QStringLiteral("—");

QString orDash(const QString& text)
{
    return text.isEmpty() ? kNothing : text;
}

// The same spelling DocumentRevisionLine uses, and the same one the
// certificates module uses: §3.2 asks for one revision line worded
// identically everywhere, and a register whose Effective column said
// "15 січ 2026" beside an overview saying "effective 15 Jan 2026" would be
// two spellings of one date in one program. QDate::toString rather than
// QLocale, which is what the rest of the application does.
QString formatDate(const QDate& date)
{
    return date.isValid() ? HouseDate::text(date) : kNothing;
}

// §5's "Applies to" as one readable phrase. The names are not available here
// — the reader hands over ids — so the counts are what it says, which is what
// a register column has room for anyway. The dialog is where the ticks are.
QString describeAppliesTo(const DocumentAppliesToSet& set)
{
    switch (set.mode) {
    case AppliesTo::All:
        return DocumentRegisterModel::tr("All vessels");
    case AppliesTo::Types:
        // Written out rather than with %n, which renders a literal "(s)"
        // without a translation file loaded — a trap this project has already
        // hit once.
        if (set.typeIds.isEmpty()) {
            return DocumentRegisterModel::tr("Vessel types — none chosen");
        }
        return set.typeIds.size() == 1
                   ? DocumentRegisterModel::tr("1 vessel type")
                   : DocumentRegisterModel::tr("%1 vessel types").arg(set.typeIds.size());
    case AppliesTo::Vessels:
        if (set.vesselIds.isEmpty()) {
            return DocumentRegisterModel::tr("Vessels — none chosen");
        }
        return set.vesselIds.size() == 1
                   ? DocumentRegisterModel::tr("1 vessel")
                   : DocumentRegisterModel::tr("%1 vessels").arg(set.vesselIds.size());
    }
    return kNothing;
}

} // namespace

DocumentRegisterModel::DocumentRegisterModel(QObject* parent)
    : QAbstractTableModel(parent)
{
}

void DocumentRegisterModel::setRows(const QList<DocumentRegisterReader::Row>& rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

QString DocumentRegisterModel::headingFor(int column)
{
    switch (column) {
    case Number:
        return tr("No.");
    case Title:
        return tr("Title");
    case Kind:
        return tr("Kind");
    case Revision:
        return tr("Rev");
    case Effective:
        return tr("Effective");
    case ChangeType:
        return tr("Change type");
    case Owner:
        return tr("Owner");
    case AppliesTo:
        return tr("Applies to");
    case NextReview:
        return tr("Next review");
    case Status:
        return tr("Status");
    default:
        return QString();
    }
}

QString DocumentRegisterModel::cellText(int row, int column) const
{
    if (row < 0 || row >= m_rows.size()) {
        return QString();
    }
    const DocumentRegisterReader::Row& line = m_rows.at(row);

    switch (column) {
    case Number:
        return orDash(line.document.documentNumber);
    case Title:
        return line.document.name;
    case Kind:
        return DocumentWords::kindCapitalised(line.document.kind);
    case Revision:
        // **A Collection has no revision of its own** — its pages are
        // published one at a time and each carry theirs (§6) — so this reads
        // "—" rather than a number that would be nobody's.
        return line.revisionNumber.has_value()
                   ? DocumentRevisionLine::label(*line.revisionNumber)
                   : kNothing;
    case Effective:
        return formatDate(line.effectiveDate);
    case ChangeType:
        return orDash(line.changeTypeName);
    case Owner:
        return orDash(line.ownerName);
    case AppliesTo:
        return describeAppliesTo(line.appliesTo);
    case NextReview:
        return line.document.reviewIntervalMonths > 0 ? formatDate(line.nextReviewDue)
                                                      : tr("No periodic review");
    case Status:
        return documentStatusName(line.status);
    default:
        return QString();
    }
}

int DocumentRegisterModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int DocumentRegisterModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant DocumentRegisterModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size()) {
        return {};
    }
    const DocumentRegisterReader::Row& line = m_rows.at(index.row());

    switch (role) {
    case Qt::DisplayRole:
        return cellText(index.row(), index.column());

    case Qt::ForegroundRole:
        // §3.6: "Due within 30 days → amber; overdue → red". On the review
        // column only, because that is the column the colour is about.
        if (index.column() == NextReview) {
            if (line.reviewUrgency == ReviewUrgency::Overdue) {
                return QBrush(QColor(0xC0, 0x39, 0x2B));
            }
            if (line.reviewUrgency == ReviewUrgency::DueSoon) {
                return QBrush(QColor(0xB9, 0x77, 0x0B));
            }
        }
        return {};

    case Qt::ToolTipRole:
        if (index.column() == Status && line.status == DocumentStatus::Archived) {
            // §3.5: the reason it went out of use, where somebody reading the
            // register will look for it.
            return orDash(line.document.archivedReason);
        }
        return cellText(index.row(), index.column());

    case SortRole:
        switch (index.column()) {
        case Revision:
            // A number, so Rev 10 sorts after Rev 2. Documents with no
            // revision sort first, which puts the drafts together.
            return line.revisionNumber.has_value() ? *line.revisionNumber : -1;
        case Effective:
            return line.effectiveDate;
        case NextReview:
            // A document with no periodic review has no date to sort by and
            // belongs at the end rather than at the top with the overdue
            // ones.
            return line.nextReviewDue.isValid() ? line.nextReviewDue : QDate(9999, 12, 31);
        default:
            return cellText(index.row(), index.column());
        }

    case DocumentIdRole:
        return line.document.id;
    case KindRole:
        return DocumentWords::kindCapitalised(line.document.kind);
    case OwnerRole:
        return line.ownerName;
    case StatusRole:
        return documentStatusName(line.status);
    case ReviewDueRole:
        return static_cast<int>(line.reviewUrgency);

    default:
        return {};
    }
}

QVariant DocumentRegisterModel::headerData(int section, Qt::Orientation orientation,
                                           int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return {};
    }
    return headingFor(section);
}
