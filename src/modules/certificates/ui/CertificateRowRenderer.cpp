#include "modules/certificates/ui/CertificateRowRenderer.h"

#include "core/HouseDate.h"

#include "modules/certificates/domain/CertificateState.h"
#include "modules/certificates/ui/CertificateListRow.h"
#include "modules/certificates/ui/DateItem.h"
#include "modules/certificates/ui/ListNumberItem.h"
#include "modules/certificates/ui/NumberItem.h"
#include "modules/certificates/ui/StatusItem.h"

#include <QTableWidget>

namespace {

// Shorter at every use below, and the only name this file needs for it.
using Column = CertificateColumn;

// The row data in CertificateListRow.h rides on the first cell, which is this
// column. Asserted rather than assumed, since the two are declared apart.
static_assert(static_cast<int>(Column::ListNumber) == CertificateRow::kDataColumn,
              "row data must live on the column fillRow() writes it to");

// The mark in the Document column (addendum §4): a plain glyph when something
// is attached and an empty cell when nothing is, with no filename and no
// button.
//
// Written as an escape rather than as a literal paperclip so that this source
// file stays pure ASCII and cannot be damaged by a tool that re-saves it in
// another encoding. QStringLiteral builds UTF-16, where U+1F4CE is a surrogate
// pair, which is exactly what Qt wants.
const QString kAttachmentGlyph = QStringLiteral(u"\U0001F4CE");

QString expiryLabel(const Certificate& certificate, const CertificateState& state)
{
    // certificate-extension-spec §7: an active extension takes the cell over,
    // with a short suffix so it is obvious at a glance that the date shown is
    // not the certificate's own. No new column — every existing sort and
    // filter behaviour stays exactly as it was.
    if (state.activeExtensionExpiry.has_value()) {
        return CertificateRowRenderer::tr("%1 — Short Term")
            .arg(HouseDate::text(*state.activeExtensionExpiry));
    }
    if (certificate.neverExpires()) {
        return CertificateRowRenderer::tr("Does not expire");
    }
    return HouseDate::text(certificate.expiryDate);
}

// The date the Expiry cell sorts by: the extension's when one is running,
// because that is the date the cell is showing, and an invalid date when the
// certificate does not expire.
QDate expiryDateFor(const Certificate& certificate, const CertificateState& state)
{
    if (state.activeExtensionExpiry.has_value()) {
        return *state.activeExtensionExpiry;
    }
    return certificate.neverExpires() ? QDate() : certificate.expiryDate;
}

// certificate-updates-spec.md §5: the stored value is a UTC instant, and what
// a reader means by "attached on the 12th" is the local date of it.
QDate attachedOn(const QDateTime& utc)
{
    return utc.isValid() ? utc.toLocalTime().date() : QDate();
}

} // namespace

CertificateRowRenderer::CertificateRowRenderer(QTableWidget& table, QObject* parent)
    : QObject(parent)
    , m_table(table)
{
}

void CertificateRowRenderer::fillRow(int row, const CertificateListRows::Row& source)
{
    const Certificate&      certificate = source.certificate;
    const CertificateState& state       = source.state;

    // The id rides on the first cell, so an edit knows which row it is
    // editing without a UUID ever being shown.
    auto* numberItem = new ListNumberItem(certificate.listNumber);
    numberItem->setData(CertificateRow::kCertificateIdRole, certificate.id);
    numberItem->setData(CertificateRow::kNeverExpiresRole, certificate.neverExpires());
    // An invalid QDate when there is no extension, which is what both buttons
    // test for (certificate-extension-spec §7).
    numberItem->setData(CertificateRow::kActiveExtensionRole,
                        state.activeExtensionExpiry.has_value()
                            ? *state.activeExtensionExpiry
                            : QDate());

    m_table.setItem(row, static_cast<int>(Column::ListNumber), numberItem);
    m_table.setItem(row, static_cast<int>(Column::Name), new QTableWidgetItem(certificate.name));

    // addendum §5: a plain field with nothing computed about it, so there is
    // no state to consult — only the certificate's own issue date. A DateItem
    // rather than formatted text, so the column sorts chronologically.
    m_table.setItem(row, static_cast<int>(Column::IssueDate),
                    new DateItem(certificate.issueDate));

    m_table.setItem(row, static_cast<int>(Column::Status), new StatusItem(state.display));
    // §2: a DateItem with a label, so the column sorts chronologically and
    // "Does not expire" — which has no date at all — stays at the bottom
    // whichever way it is sorted.
    m_table.setItem(row, static_cast<int>(Column::Expiry),
                    new DateItem(expiryDateFor(certificate, state),
                                 expiryLabel(certificate, state)));

    // certificate-list-status-spec §5: blank unless there is an outstanding
    // survey window to show. A DateItem renders an invalid date as a blank
    // cell, so "is there a window" needs no separate test here — and these two
    // sort chronologically alongside Issue Date rather than as text.
    m_table.setItem(row, static_cast<int>(Column::SurveyFrom), new DateItem(state.windowOpens));
    m_table.setItem(row, static_cast<int>(Column::SurveyTo), new DateItem(state.windowCloses));

    // §6: the raw signed number, negative once overdue. A certificate that
    // never expires has no meaningful count, and a bare 0 would read as "due
    // today", so that cell is left blank instead.
    auto* daysItem = new NumberItem;
    // An active extension supplies a date to count to even for a certificate
    // that has none of its own, so the cell is driven by whether the state
    // actually counted to something rather than by the certificate alone.
    if (certificate.expiryDate.isValid() || state.activeExtensionExpiry.has_value()) {
        // Stored as a number, not text, so the column sorts numerically
        // rather than putting "-7" after "10".
        daysItem->setNumber(state.daysLeft);
    }
    m_table.setItem(row, static_cast<int>(Column::DaysLeft), daysItem);

    const QDate attached = attachedOn(source.attachedAt);

    auto* attachmentItem =
        new QTableWidgetItem(source.hasDocument ? kAttachmentGlyph : QString());
    attachmentItem->setTextAlignment(Qt::AlignCenter);
    if (source.hasDocument) {
        // §5: the tooltip carries the date, because the glyph alone says only
        // that there is something and the date is the thing being tracked.
        attachmentItem->setToolTip(attached.isValid()
                                       ? tr("Attached %1 — click to open")
                                             .arg(HouseDate::text(attached))
                                       : tr("Click to open the attached document."));
    }
    m_table.setItem(row, static_cast<int>(Column::Attachment), attachmentItem);

    // §5: blank with no document, and a DateItem so it sorts chronologically
    // like the other date columns rather than by the day of the month.
    m_table.setItem(row, static_cast<int>(Column::Attached), new DateItem(attached));
}
