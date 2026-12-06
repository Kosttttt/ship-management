#pragma once

#include <QByteArray>
#include <QSize>
#include <QString>

class QSplitter;
class QWidget;

// Remembering where the user left a divider, and how big they made a dialog
// (documents-layout-spec.md §2.3, §2.4).
//
// A user-interface preference, not fleet data, so it belongs in QSettings
// rather than in `app_setting` or anywhere else in the database — exactly the
// reasoning TableHeaderSettings is built on. "I like the tree narrow" should
// not replicate to a ship in a sync, or mean anything on another
// installation.
//
// **It is the same idea as TableHeaderSettings, and that file says so**: it
// notes that when a second module wants this, it should move somewhere shared
// rather than be copied. There is nowhere shared yet — core/ must stay usable
// without a window (CLAUDE.md §4) and links no widgets, and app/ already
// links this module, so a module cannot link back. Making that shared home is
// a decision for the developer rather than something to slip into a layout
// round, so this lives here for now, holds no certificate or document
// knowledge, and is ready to move.
namespace DocumentWidgetState {

// Restores a splitter's handle positions, and keeps saving them as they are
// dragged. Does nothing the first time, which is not an error — it is every
// user's first run, and whatever the code set stands.
void remember(QSplitter* splitter, const QString& key);

// Opens a dialog at the size it was last left, or — the first time — at a
// share of the window it belongs to (§2.4: about 70%), and saves the size
// whenever it changes.
//
// `fallbackShare` is that share. The dialog stays resizable either way; this
// only decides where it starts.
void rememberSize(QWidget* dialog, const QString& key, double fallbackShare = 0.7);

// Forgets a remembered splitter position, so the next screen starts from
// whatever the code sets (documents-discoverability-spec.md §6: "Reset
// layout restores the default widths"). The caller then applies those
// defaults, because what they are is the screen's business, not this file's.
void forgetSplitter(const QString& key);

// Whether a foldable panel was left folded (document-library-spec.md §5:
// "the fold state and widths are remembered").
//
// `defaultFolded` is the answer the first time, before the user has ever
// folded that panel — which lets the attachments panel keep its own §2.3
// rule, "folded when the page has no files", as its default while still
// honouring a choice the user has actually made.
bool foldedState(const QString& key, bool defaultFolded);
void setFoldedState(const QString& key, bool folded);

// Whether a remembered tick was left ticked — §3.5's "Show archived"
// (document-control-register-spec.md). The same mechanism as foldedState,
// under a name that says what it holds: "the library somebody is tidying
// stays as they left it".
bool tickedState(const QString& key, bool defaultTicked);
void setTickedState(const QString& key, bool ticked);

// For the tests: where these values are stored, so a throwaway settings file
// can be pointed at and the real one never touched (CLAUDE.md §10.1).
void   setSettingsFileOverride(const QString& filePath);
QString settingsFileOverride();

} // namespace DocumentWidgetState
