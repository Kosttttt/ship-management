#pragma once

class QDateEdit;

// **Puts a date editor into the house format**
// (documents-editor-fixes-spec.md §2.4, certificate-updates-spec.md §4).
//
// A QDateEdit renders its own text, and it does so in `QLocale::system()`, so
// setting the pattern is not enough: the editor has to be given the locale as
// well. Date editors across two modules and the shell need that done the same
// way, and another will be written one day — so it is done here and nowhere
// else, and `tst_HouseDateFormat` reads the source to check that no editor
// has gone back to setting a format of its own.
//
// Since `certificate-updates-spec.md` §4 an editor also gets the **entry**
// format, `dd/MM/yyyy`, rather than the display format `dd MMM yyyy`. The two
// are genuinely different jobs: a reader wants the month spelled out, and a
// person typing wants digits. `core/HouseDate` holds both patterns; this is
// the one place that decides which of them a *field* gets.
//
// In `widgets/` rather than `core/` because it touches a widget and core has
// no screens (`CLAUDE.md` §8); the formats themselves are `core/HouseDate`,
// which the domain layer and the report builder also use.
namespace HouseDateEdit {

// Sets the entry format, the locale, and the separator-key handling below.
// Safe to call on a null pointer, and safe to call twice.
void apply(QDateEdit* edit);

} // namespace HouseDateEdit
