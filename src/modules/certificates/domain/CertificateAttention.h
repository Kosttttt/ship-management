#pragma once

#include "modules/certificates/domain/CertificateState.h"

#include <QDate>

// **Does this certificate need somebody's attention today?**
// (certificate-updates-spec.md §3.)
//
// One function, and every consumer calls it: the list's ⚠ filter, the
// category tab marks and `CertificateAlertProvider`. Before this round each
// of the three decided for itself, by testing `display != Valid`, and the
// roadmap had carried "badge and list share one calculation" as debt ever
// since. They happened to agree, so the duplication cost nothing — until the
// developer asked for the rule to change, at which point three copies is
// three chances to change only two of them.
//
// **The rule.** Expired, Survey Overdue, Critical and Expiring Soon always
// count, exactly as before. "Due Soon" — a survey window that has not opened
// yet — never counts: nothing can be done about it and nothing goes wrong on
// that date. An **open** window counts only once it is within
// `surveyClosingDays` of closing.
//
// **Why the open window stopped counting.** An intermediate window is open
// from three months before the second anniversary to three months after the
// third — eighteen months — and an annual window for six. A certificate sat
// in the attention line for that entire time, so the line was never empty and
// had stopped being read. The row is still coloured and still reads "Survey
// Due" throughout; what changed is only whether it is *counted*.
//
// `today` is a parameter for the same reason computeCertificateState() takes
// one: this rule never reads the clock either.
//
// **Its own file** rather than another forty lines of CertificateState.cpp,
// which reached 325 lines with it inside (CLAUDE.md §9). The seam is a real
// one: computeCertificateState() says what is *true* of a certificate, and
// this says whether what is true is worth interrupting somebody about —
// which depends on a threshold somebody chose. Same layer, same folder, no
// new dependency.
bool needsAttention(const CertificateState& state, const AlertThresholds& thresholds,
                    QDate today);
