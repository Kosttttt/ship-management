#pragma once

#include <QString>
#include <QStringList>

struct Certificate;

// **"Does this certificate match what was typed in the search box?"**
// (certificate-updates-spec.md §1.)
//
// A pure function, in the service layer and not in the widget, because it is
// a decision about what the value should be rather than how to show it
// (`CLAUDE.md` §4 rule 3) — and because it is the kind of rule that is easy
// to get subtly wrong and easy to unit-test. §1 asks for it here by name.
//
// It is deliberately plain: a case-insensitive "contains", no wildcards and
// no regular expressions. A person typing in a list of ninety certificates
// wants the rows to narrow, not a query language.
namespace CertificateSearch {

// True when every word in `text` appears somewhere in the certificate.
//
// **Seven fields**, three of which are not columns on screen: No., name,
// certificate number, issued by, place of issue, applies to, and notes. That
// is why the box carries a tooltip naming them — a row that matched on the
// notes and showed nothing to explain why would look like a bug.
//
// **Several words narrow the result.** "IOPP 2025" keeps a row only if both
// words are found, though not necessarily in the same field: the name may
// hold one and the certificate number the other, which is exactly how
// somebody searches when they half-remember a document.
//
// Empty or blank text matches everything, so a cleared box is not a filter.
bool matches(const Certificate& certificate, const QString& text);

// The searchable fields, in the order above, as a reader's words. The search
// box's tooltip is built from this, so the list a user is told about and the
// list actually searched cannot drift apart.
QStringList fieldNames();

} // namespace CertificateSearch
