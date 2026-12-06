#pragma once

#include "modules/documents/domain/DocumentControl.h"

#include <QHash>
#include <QString>

class QSqlDatabase;

// `document_applies_to` — the vessel types and vessels a document applies to
// (document-control-register-spec.md §5, §7). The only file holding SQL for
// that table (CLAUDE.md §4 rule 2).
//
// No permission checks: both callers are a repository or the properties
// write, which has already asked whether the change is allowed. A second copy
// of that question is how two answers start to disagree.
class DocumentAppliesTo
{
public:
    DocumentAppliesTo(QSqlDatabase& database, const QString& nodeId);

    // One document's whole answer. The mode comes from the document row, so
    // it is passed in rather than read again here.
    bool setFor(const QString& documentId, AppliesTo mode, DocumentAppliesToSet* set);

    // Every document's ticked rows in one query — what the register needs,
    // which must not read one row per document (§8).
    bool allTypeIds(QHash<QString, QStringList>* byDocument);
    bool allVesselIds(QHash<QString, QStringList>* byDocument);

    // **Replaces the set.** The old rows are soft deleted and the new ones
    // written; the caller holds the transaction, because §7 asks for the
    // replacement to be one (a document with half of two answers is worse
    // than a document with the old one).
    bool replace(const QString& documentId, const QStringList& typeIds,
                 const QStringList& vesselIds);

    QString errorString() const;

private:
    bool insertRow(const QString& documentId, const QString& vesselTypeId,
                   const QString& vesselId);

    // One query for the whole table, grouped by document. Both public
    // all*() calls are this with a different column.
    bool allOf(const QString& column, QHash<QString, QStringList>* byDocument);

    QSqlDatabase& m_database;
    QString       m_nodeId;
    QString       m_errorString;
};
