#pragma once

#include "modules/certificates/service/CertificateListRows.h"

#include <QWidget>

struct Certificate;
struct CertificateState;

class AppSettingRepository;
class CertificateAttachmentRepository;
class CertificateAttachmentService;
class CertificateCsvExporter;
class CertificateCsvImporter;
class CertificateCategoryTabs;
class CertificateExtensionRepository;
class CertificateIoActions;
class CertificateListActions;
class CertificateListFilterBar;
class CertificateListTableArea;
class CertificateReportBuilder;
class CertificateRowRenderer;
class CertificateRepository;
class EndorsementRepository;
class InstallationContext;
class QPushButton;
class QStackedWidget;
class QTableWidget;
class QTableWidgetItem;

// The certificate list for one vessel (certificate-crud-spec §5).
//
// Unlike vessels, this screen is not split in two by installation mode. A
// vessel in VESSEL mode is inherently singular; its certificates are not — one
// ship carries dozens. So both modes use this same widget, and the only
// difference is whether MainWindow puts a vessel selector above it.
//
// This class gathers what goes on screen and places the pieces. The pieces
// themselves are their own classes: CertificateListTableArea is the table and
// what it says when nothing matches, CertificateListFilterBar is the search
// and the three drop-downs, CertificateRowRenderer fills each row, and the
// two selection-driven actions — Renew and the short-term extension button —
// live in CertificateListActions, which owns their buttons and asks for a
// reload when it has changed something.
class CertificateListWidget : public QWidget
{
    Q_OBJECT

public:
    CertificateListWidget(CertificateRepository&           repository,
                          EndorsementRepository&           endorsements,
                          CertificateExtensionRepository&  extensions,
                          CertificateAttachmentService&    attachments,
                          CertificateAttachmentRepository& attachmentRows,
                          AppSettingRepository&            appSettings,
                          CertificateCsvExporter&          csvExporter,
                          CertificateCsvImporter&          csvImporter,
                          CertificateReportBuilder&        reportBuilder,
                          const InstallationContext&       installation,
                          QWidget*                         parent = nullptr);

    // OFFICE: called by MainWindow when the toolbar selector changes. An empty
    // id returns the screen to the "select a vessel" prompt.
    // VESSEL: called once at construction and never again.
    void setVesselId(const QString& vesselId);

    QString vesselId() const;

    // Turns the "needs attention" filter on or off from outside — the banner's
    // drill-down uses it (alerts-spec.md §8). Since
    // certificate-updates-spec.md §2 that means picking or un-picking the
    // Status drop-down's ⚠ entry, and the drill-down also clears the search
    // and returns Document to All, so that View cannot land on an empty table.
    void setNeedsAttentionFilter(bool on);

    void reload();

signals:
    // Emitted at the end of a successful reload(), so the sidebar badge can
    // follow anything that could plausibly have changed the count — a vessel
    // switch, a filter changing, or a certificate or endorsement dialog
    // closing (alerts-spec.md §6).
    void certificatesChanged();

private:
    // Add is not selection-driven — it needs only a vessel — and a
    // double-click carries the row it was aimed at, so neither of these
    // belongs with the selection-driven actions.
    void addCertificate();
    void editCertificate(QTableWidgetItem* item);

    // certificate-attachment-addendum-spec §4. A single click in the Document
    // column opens that row's attached document; a click anywhere else does
    // nothing, and double-click keeps opening Edit Certificate everywhere
    // including this column.
    void openAttachmentIfDocumentColumn(int row, int column);

    void updateVisibleState();

    CertificateRepository&          m_repository;
    EndorsementRepository&          m_endorsements;
    CertificateExtensionRepository& m_extensions;
    CertificateAttachmentService&   m_attachments;
    QString                         m_vesselId;

    // Decides what goes in the rows, a layer down: CLAUDE.md §4 rule 3 keeps
    // business rules out of a widget (housekeeping-round-spec §3.2). Held by
    // value because it is this screen's own, not shared with anything.
    CertificateListRows             m_rowSource;

    // QObject children of this widget, so Qt's parent-child ownership deletes
    // them (CLAUDE.md §9). The two action objects must be constructed after
    // the table, which they watch for selection changes.
    CertificateListActions* m_actions   = nullptr;
    CertificateIoActions*   m_ioActions = nullptr;
    CertificateRowRenderer* m_rows      = nullptr;

    // The category filter above the table (certificate-category-tabs-spec).
    CertificateCategoryTabs* m_categoryTabs = nullptr;

    // Search, Status, Document and Sort by (certificate-updates-spec.md §1
    // and §2).
    CertificateListFilterBar* m_filters = nullptr;

    // The table, its remembered columns, the "nothing matches" message and
    // the "Showing 12 of 87" line.
    CertificateListTableArea* m_tableArea = nullptr;

    QStackedWidget* m_stack     = nullptr;
    QTableWidget*   m_table     = nullptr;
    QPushButton*    m_addButton = nullptr;
};
