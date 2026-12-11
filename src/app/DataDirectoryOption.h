#pragma once

#include <QString>
#include <QStringList>

// **`--data-dir <folder>`: run the application against a throwaway data
// folder** (`CLAUDE.md` §10.1).
//
// Why this exists. A manual run for a visual check must never write into the
// real per-user folder, and on this Windows machine `%APPDATA%` as a shell
// resolves it and the folder the running application actually reads are two
// different files with the same-looking name — which is how a real database
// was once deleted by a "quick visual check". §10.1's answer is that a manual
// run points somewhere else entirely, "a temporary folder passed via whatever
// mechanism `core/Database` uses to resolve its path". This is that mechanism,
// and it was already recorded as wanted in `docs/roadmap-and-pending.md`.
//
// One option moves **everything** that would otherwise be written outside the
// build: the database file, the log folder, and every remembered window state
// — splitter positions, folded panels, the last Settings tab, the alert
// thresholds, the backup folder. Moving the database alone would leave a
// manual run still rearranging the real installation's windows.
//
// In `app/` rather than `core/` because it reaches into two modules' settings
// holders, and core knows nothing of modules (`CLAUDE.md` §5).
namespace DataDirectoryOption {

// Reads `--data-dir <folder>` (or `--data-dir=<folder>`) from `arguments`.
//
// Returns the folder it applied, or an empty string when the option was not
// given — in which case nothing is changed and the application runs against
// the real folder as always. On a malformed option, returns an empty string
// and sets `*error`; the caller should refuse to start rather than fall back
// to the real folder, because a typo must not silently open live data.
QString applyFrom(const QStringList& arguments, QString* error);

// The text appended to the window title during such a run, so that no
// screenshot of a manual check can be mistaken for the real installation
// and nothing typed into it is thought to have been kept.
QString windowTitleMarker(const QString& folder);

// Whether a file can actually be created in `folder`. An existing folder
// that cannot be written to has to be refused for the same reason a missing
// one that cannot be created is: falling back to the real folder would be
// the one outcome `--data-dir` exists to prevent.
bool folderIsWritable(const QString& folder);

} // namespace DataDirectoryOption
