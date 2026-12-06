#pragma once

#include <QDialog>

class LookupItemRepository;

// **⋯ → Lists…** — the two short lists this module owns: owner departments
// and change types (document-control-register-spec.md §4).
//
// Inside Documents rather than in Settings, which §4 gives the reason for:
// adding to a module must not require a change in the shell (CLAUDE.md §7).
// Vessel types are edited in Settings instead, because the vessel record is
// core's.
//
// Office only. On a vessel installation the lists are shown and cannot be
// changed — they arrive by package in step 7 — which the repository refuses
// as well, so the greyed buttons here are a courtesy and not the rule.
class DocumentListsDialog : public QDialog
{
    Q_OBJECT

public:
    DocumentListsDialog(LookupItemRepository& lookups, bool isOffice, QWidget* parent = nullptr);
};
