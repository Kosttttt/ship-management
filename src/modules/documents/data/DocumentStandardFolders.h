#pragma once

#include "modules/documents/domain/DocumentFolder.h"

#include <QList>
#include <QString>

#include <optional>

class DocumentLibraryScope;
class QSqlDatabase;

// The standard vessel folder structure, and applying it to a library
// (document-library-spec.md §2, §3).
//
// The office defines one structure; every vessel library starts with it —
// new vessels automatically, existing ones through **Apply standard
// folders**, which *adds missing folders only* and never moves, renames or
// deletes anything.
//
// This class owns `document_standard_folder` — the structure itself. Putting
// it into a library is DocumentStandardFolderApplier, beside this class: the
// same division the screen makes between **Standard vessel folders…**, which
// edits the template, and **Apply standard folders**, which uses it (§5).
//
// Together they replace DocumentVesselSpaces, which gave every vessel one automatic
// space. §3.2 retires that: the standard folders take its place, and the
// space each vessel already has became a Collection document at the top of
// its library.
//
// **Office only** (§4). On a vessel the table is simply empty until step 6's
// packages arrive, so Apply has nothing to add — which is the right
// behaviour on a ship rather than a special case to write.
class DocumentStandardFolders
{
public:
    DocumentStandardFolders(QSqlDatabase& database, DocumentLibraryScope& scope,
                            const QString& nodeId);

    // The structure, by parent and position. The dialog builds its tree from
    // parentId, as the library tree does.
    bool list(QList<DocumentStandardFolder>* folders);

    bool create(const QString& parentId, const QString& name, QString* newId = nullptr);
    bool rename(const QString& id, const QString& name);
    bool softDelete(const QString& id);

    // The default structure the developer described in §1 — Shipboard
    // manuals, and Drawings with General, Hull and Engine under it — written
    // once, the first time anybody looks, and only into an empty table.
    //
    // Here rather than in migration 016 because a row needs an origin_node
    // and a migration has no installation to ask (CLAUDE.md §6.5). The office
    // is expected to edit it; nothing re-seeds it afterwards, even if the
    // office deletes every row.
    bool ensureSeeded(int* createdCount = nullptr);

    QString errorString() const;

private:
    // Fails with §4's sentence when this is not an office installation.
    bool officeOnly();

    QSqlDatabase&         m_database;
    DocumentLibraryScope& m_scope;
    QString               m_nodeId;
    QString               m_errorString;
};
