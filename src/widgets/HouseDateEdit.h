#pragma once

class QDateEdit;

// **Puts a date editor into the house format**
// (documents-editor-fixes-spec.md §2.4).
//
// A QDateEdit renders its own text, and it does so in `QLocale::system()`, so
// setting the pattern is not enough: the editor has to be given the locale as
// well. Five date editors across two modules and the shell need that done the
// same way, and a sixth will be written one day — so it is done here and
// nowhere else, and `tst_HouseDateFormat` reads the source to check that no
// editor has gone back to setting a format of its own.
//
// In `widgets/` rather than `core/` because it touches a widget and core has
// no screens (`CLAUDE.md` §8); the format itself is `core/HouseDate`, which
// the domain layer and the report builder also use.
namespace HouseDateEdit {

// Sets the display format and the locale. Safe to call on a null pointer.
void apply(QDateEdit* edit);

} // namespace HouseDateEdit
