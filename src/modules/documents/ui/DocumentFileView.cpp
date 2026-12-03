#include "modules/documents/ui/DocumentFileView.h"

#include "modules/documents/domain/DocumentAttachment.h"

#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

DocumentFileView::DocumentFileView(QWidget* parent)
    : QWidget(parent)
{
    m_breadcrumb = new QLabel(QString(), this);
    m_breadcrumb->setObjectName(QStringLiteral("fileBreadcrumb"));
    m_breadcrumb->setWordWrap(true);
    QFont crumbFont = m_breadcrumb->font();
    crumbFont.setBold(true);
    m_breadcrumb->setFont(crumbFont);

    m_heading = new QLabel(QString(), this);
    m_heading->setObjectName(QStringLiteral("fileDocumentName"));
    QFont headingFont = m_heading->font();
    headingFont.setPointSize(headingFont.pointSize() + 3);
    headingFont.setBold(true);
    m_heading->setFont(headingFont);

    m_revision = new QLabel(QString(), this);
    m_revision->setObjectName(QStringLiteral("fileRevisionLine"));
    m_revision->setEnabled(false); // renders as secondary text

    m_fileLine = new QLabel(QString(), this);
    m_fileLine->setObjectName(QStringLiteral("fileVersionLine"));
    m_fileLine->setWordWrap(true);

    m_note = new QLabel(QString(), this);
    m_note->setObjectName(QStringLiteral("fileVersionNote"));
    m_note->setWordWrap(true);

    // The same marker a page with a draft gets, in the same words, because
    // it is the same state (documents-layout-spec.md §1).
    m_pending = new QLabel(QString(), this);
    m_pending->setObjectName(QStringLiteral("fileUnpublishedNotice"));
    m_pending->setWordWrap(true);

    m_openButton    = new QPushButton(tr("&Open"), this);
    m_saveAsButton  = new QPushButton(tr("Sa&ve as…"), this);
    m_uploadButton  = new QPushButton(tr("&Upload new version…"), this);
    m_publishButton = new QPushButton(tr("&Publish…"), this);
    m_historyButton = new QPushButton(tr("&History"), this);
    m_openButton->setObjectName(QStringLiteral("openFileButton"));
    m_saveAsButton->setObjectName(QStringLiteral("saveFileAsButton"));
    m_uploadButton->setObjectName(QStringLiteral("uploadFileVersionButton"));
    m_publishButton->setObjectName(QStringLiteral("publishFileButton"));
    m_historyButton->setObjectName(QStringLiteral("fileHistoryButton"));

    auto* buttons = new QHBoxLayout;
    buttons->setContentsMargins(0, 0, 0, 0);
    buttons->addWidget(m_openButton);
    buttons->addWidget(m_saveAsButton);
    buttons->addWidget(m_uploadButton);
    buttons->addWidget(m_publishButton);
    buttons->addWidget(m_historyButton);
    buttons->addStretch();

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_breadcrumb);
    layout->addWidget(m_heading);
    layout->addWidget(m_revision);
    layout->addLayout(buttons);
    layout->addWidget(m_pending);
    layout->addWidget(m_fileLine);
    layout->addWidget(m_note);
    layout->addStretch(1);

    connect(m_openButton, &QPushButton::clicked, this, &DocumentFileView::openRequested);
    connect(m_saveAsButton, &QPushButton::clicked, this, &DocumentFileView::saveAsRequested);
    connect(m_uploadButton, &QPushButton::clicked, this, &DocumentFileView::uploadRequested);
    connect(m_publishButton, &QPushButton::clicked, this, &DocumentFileView::publishRequested);
    connect(m_historyButton, &QPushButton::clicked, this, &DocumentFileView::historyRequested);
}

void DocumentFileView::showFor(const DocumentSpace& document, const DocumentFileState& state,
                               const QStringList& trail, bool editable)
{
    m_breadcrumb->setText(trail.join(QStringLiteral(" › ")));
    m_heading->setText(document.name);

    const std::optional<DocumentFileVersion> shown = state.latest();
    m_versionId = shown.has_value() ? shown->id : QString();

    if (!shown.has_value()) {
        // A File document somebody has just created: there is nothing to
        // open yet, and saying so is better than five greyed buttons with no
        // explanation.
        m_revision->setText(tr("No file uploaded yet"));
        m_fileLine->clear();
        m_note->clear();
        m_pending->clear();
    } else {
        m_revision->setText(state.current.has_value()
                                ? tr("Rev %1 · %2")
                                      .arg(*state.current->publishedAs)
                                      .arg(state.current->uploadedAt.toLocalTime().toString(
                                          QStringLiteral("dd MMM yyyy")))
                                : tr("Not published"));

        // Name, size and the office's label, on one line, because that is
        // how a drawing register reads: "GA-1042.pdf · 2.4 MB · Rev 3 —
        // approved DNV 12 May 2024".
        QStringList parts;
        parts << shown->originalFileName
              << DocumentAttachmentLimits::formatSize(shown->sizeBytes);
        if (!shown->label.isEmpty()) {
            parts << shown->label;
        }
        parts << shown->uploadedAt.toLocalTime().toString(QStringLiteral("dd MMM yyyy"));
        m_fileLine->setText(parts.join(QStringLiteral(" · ")));

        m_note->setText(shown->note);
        m_pending->setText(state.hasUnpublishedChanges()
                               ? tr("This document has an unpublished new version. Everybody "
                                    "reading it still gets the published one.")
                               : QString());
    }

    const bool haveAFile = shown.has_value();
    m_openButton->setEnabled(haveAFile);
    m_saveAsButton->setEnabled(haveAFile);
    m_historyButton->setEnabled(haveAFile);

    // §4: a vessel may read a company document and may not change it. Open
    // and Save as… are not changes.
    m_uploadButton->setEnabled(editable);
    m_publishButton->setEnabled(editable && state.hasUnpublishedChanges());
}
