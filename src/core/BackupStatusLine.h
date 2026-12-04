#pragma once

#include "core/AutomaticBackup.h"

#include <QString>

// **The startup line about the automatic backup**
// (documents-discoverability-spec.md §7).
//
// §1 records what the old line got wrong: "Automatic backup did not run — see
// Settings" appeared at every start, said nothing about **why**, and left the
// reader to find the Settings section themselves. §7 asks for the reason
// ("the backup folder D:\… is not available", "no folder chosen") and a link.
//
// Its own function rather than four lines inside main(): main() cannot be
// tested, and the sentence a person reads every morning is worth a test. It
// reads nothing and writes nothing — an outcome and a folder in, two strings
// out.
namespace BackupStatusLine {

struct Line {
    // What the status bar says. Empty when there is nothing worth saying,
    // which is the ordinary case: today's backup was already there.
    QString text;

    // The words the link is on, empty when the line needs none. A line that
    // reports a success has nowhere useful to go.
    QString linkText;

    bool isEmpty() const { return text.isEmpty(); }
    bool hasLink() const { return !linkText.isEmpty(); }
};

// `folder` is the configured automatic-backup folder, `savedPath` what was
// written when something was, and `reason` the sentence AutomaticBackup gave
// for a failure.
Line forOutcome(AutomaticBackup::Outcome outcome, const QString& folder,
                const QString& savedPath, const QString& reason);

} // namespace BackupStatusLine
