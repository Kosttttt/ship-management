#include "modules/documents/domain/DocumentDraftSnapshot.h"

QString draftSnapshotReasonCode(DraftSnapshotReason reason)
{
    switch (reason) {
    case DraftSnapshotReason::BeforeEditing:
        return QStringLiteral("BEFORE_EDITING");
    case DraftSnapshotReason::BeforeDiscarding:
        return QStringLiteral("BEFORE_DISCARDING");
    case DraftSnapshotReason::BeforeRestoring:
        return QStringLiteral("BEFORE_RESTORING");
    case DraftSnapshotReason::BeforeImport:
        return QStringLiteral("BEFORE_IMPORT");
    }
    return QStringLiteral("BEFORE_EDITING");
}

// An unknown code reads as "before editing" rather than refusing the row: a
// snapshot whose reason cannot be spelled is still the text somebody needs
// back, and migration 019's CHECK means only this program's own codes are
// ever stored.
DraftSnapshotReason draftSnapshotReasonFromCode(const QString& code)
{
    if (code == QLatin1String("BEFORE_DISCARDING")) {
        return DraftSnapshotReason::BeforeDiscarding;
    }
    if (code == QLatin1String("BEFORE_RESTORING")) {
        return DraftSnapshotReason::BeforeRestoring;
    }
    if (code == QLatin1String("BEFORE_IMPORT")) {
        return DraftSnapshotReason::BeforeImport;
    }
    return DraftSnapshotReason::BeforeEditing;
}
