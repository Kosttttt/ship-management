#include "modules/documents/data/DocumentRevisionRows.h"

#include "modules/documents/data/DocumentSql.h"

#include <QSqlQuery>

QString DocumentRevisionRows::pageColumns()
{
    return QStringLiteral("r.id, r.page_id, r.number, r.space_revision_id, r.title,"
                          " r.content, r.note, r.created_at, r.created_by,"
                          " r.change_type_id, r.effective_date");
}

DocumentPageRevision DocumentRevisionRows::pageFrom(const QSqlQuery& query)
{
    DocumentPageRevision revision;
    revision.id              = query.value(0).toString();
    revision.pageId          = query.value(1).toString();
    revision.number          = query.value(2).toInt();
    revision.spaceRevisionId = query.value(3).toString();
    revision.title           = query.value(4).toString();
    revision.content         = query.value(5).toString();
    revision.note            = query.value(6).toString();
    revision.publishedAtUtc  = DocumentSql::fromUtcText(query.value(7).toString());
    revision.createdBy       = query.value(8).toString();

    // document-control-register-spec.md §3.2: the revision line, read
    // wherever a revision is read.
    revision.changeTypeId  = query.value(9).toString();
    revision.effectiveDate = DocumentSql::fromDateText(query.value(10).toString());
    return revision;
}

QString DocumentRevisionRows::spaceColumns()
{
    return QStringLiteral("id, space_id, number, note, created_at, created_by,"
                          " change_type_id, effective_date");
}

DocumentSpaceRevision DocumentRevisionRows::spaceFrom(const QSqlQuery& query)
{
    DocumentSpaceRevision revision;
    revision.id             = query.value(0).toString();
    revision.spaceId        = query.value(1).toString();
    revision.number         = query.value(2).toInt();
    revision.note           = query.value(3).toString();
    revision.publishedAtUtc = DocumentSql::fromUtcText(query.value(4).toString());
    revision.createdBy      = query.value(5).toString();

    // §3.2, and §3.4 with it: the Record of Revisions shows the same
    // revision line as everywhere else, and dates its superseded marks from
    // the current revision.
    revision.changeTypeId  = query.value(6).toString();
    revision.effectiveDate = DocumentSql::fromDateText(query.value(7).toString());
    return revision;
}
