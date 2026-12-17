#pragma once

#include <QDate>
#include <QString>

// The application's one settings row (settings-app-setting-spec §4).
//
// Core-owned, and deliberately free of any dependency on the certificates
// module: these are three plain numbers, and only the certificates module
// happens to be the one consumer today. The translation into that module's
// AlertThresholds happens on its side of the boundary, not here.
//
// No validation lives in the struct — that is the repository's job, the same
// convention Vessel and Certificate already follow. The audit columns are
// likewise absent for the same reason they are absent there: the repository
// owns them.
struct AppSetting {
    QString id;

    int criticalDays     = 30;
    int expiringSoonDays = 60;
    int dueSoonDays      = 90;

    // How near the close of an open survey window has to be before that
    // window counts as needing attention (certificate-updates-spec.md §3).
    //
    // The other three say "warn me this far ahead"; this one says "stop
    // warning me until this near", which is why it is not part of their
    // strictly-increasing chain. An annual window is open for six months and
    // an intermediate one for eighteen, and a warning that lasts that long is
    // not a warning.
    int surveyClosingDays = 30;

    // An invalid QDate means the daily toast has never been shown. Stored
    // from step 8, read and written from step 9.
    QDate lastAlertToastDate;
};
