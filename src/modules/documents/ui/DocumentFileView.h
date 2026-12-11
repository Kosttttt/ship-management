#pragma once

#include "modules/documents/domain/DocumentFileVersion.h"
#include "modules/documents/domain/DocumentSpace.h"

#include <QString>
#include <QStringList>
#include <QWidget>

class DocumentTrailLabel;
class QLabel;
class QPushButton;

// The middle column for a **File document** (document-library-spec.md §5):
// its current version — name, label, date, note — and Open, Save as…,
// Upload new version…, Publish…, History.
//
// It is to a File document what DocumentPageView is to a page, and it is a
// separate widget for the same reason the two are separate things: a File
// document has no pages, no editor and no breadcrumb into itself, and a page
// view that grew an "or else it is a file" branch would be two screens in one
// file.
//
// It decides nothing. It shows what DocumentFileState says and reports which
// button was pressed; whether this library may be written to is the
// repository's answer, passed in as `editable` (§4).
class DocumentFileView : public QWidget
{
    Q_OBJECT

public:
    explicit DocumentFileView(QWidget* parent = nullptr);

    // Shows one File document. `trail` is the breadcrumb, ancestors first.
    // `editable` greys Upload and Publish for a library this installation may
    // only read — Open and Save as… stay offered, exactly as they do for an
    // attachment on a company page.
    void showFor(const DocumentSpace& document, const DocumentFileState& state,
                 const QString& revisionLine,
                 const QStringList& trail, bool editable);

    // The version Open and Save as… act on: what the view is showing, which
    // is the uploaded version when there is one (DocumentFileState::latest).
    QString shownVersionId() const { return m_versionId; }

signals:
    void openRequested();
    void saveAsRequested();
    void uploadRequested();
    void publishRequested();
    void historyRequested();

private:
    DocumentTrailLabel* m_breadcrumb = nullptr;
    QLabel*      m_heading    = nullptr;
    QLabel*      m_revision   = nullptr;
    QLabel*      m_fileLine   = nullptr;
    QLabel*      m_note       = nullptr;
    QLabel*      m_pending    = nullptr;
    QPushButton* m_openButton      = nullptr;
    QPushButton* m_saveAsButton    = nullptr;
    QPushButton* m_uploadButton    = nullptr;
    QPushButton* m_publishButton   = nullptr;
    QPushButton* m_historyButton   = nullptr;

    // Which version the lines above describe, so Open and Save as… cannot
    // act on a different one than the person is reading about.
    QString m_versionId;
};
