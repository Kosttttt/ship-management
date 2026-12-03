#pragma once

#include "modules/documents/domain/DocumentPage.h"

#include <QString>

class DocumentRevisionStore;
class QTreeWidgetItem;

// How one page looks in the tree: what it is called, and the two marks it can
// carry (document-management-spec.md §5, §6.3).
//
// Split from DocumentTreePanel for size (CLAUDE.md §9), the same cut the
// certificates module made when its row rendering came out of
// `CertificateListWidget` (housekeeping-round-spec §3). The panel knows which
// pages there are and which is selected; this knows what each one should look
// like.
namespace DocumentTreeRow {

// The title to show: the draft's when the text has been edited, and the
// published one otherwise — so the tree reads like what the author is
// working on.
QString titleOf(const DocumentPage& page, DocumentRevisionStore& revisions);

// The marks. `unpublished` is the one answer from DocumentPageStatus — its
// text **or** its files (documents-layout-spec.md §1.3) — and is passed in
// rather than worked out here, because deciding it is not a drawing job.
void decorate(QTreeWidgetItem* item, const DocumentPage& page, const QString& title,
              bool unpublished);

} // namespace DocumentTreeRow
