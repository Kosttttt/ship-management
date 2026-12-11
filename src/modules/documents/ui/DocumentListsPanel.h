#pragma once

#include <QWidget>

class LookupItemRepository;

// **The two short lists this module owns** — owner departments and change
// types (document-control-register-spec.md §4) — as a panel, so the same
// editors can appear in two places without being written twice.
//
// It is shown by `⋯ → Lists…` inside Documents, where it has always been,
// and **also as a Documents tab in Settings**
// (documents-editor-fixes-spec.md §3.5): the developer looked for them in
// Settings, which is where the vessel types are, and did not find them.
// Both ways reach the same editors, so there is nothing to keep in step.
//
// Office only, in the sense that on a vessel installation the lists are
// shown and cannot be changed — they arrive by package in step 9. The
// repository refuses the write as well, so the greyed buttons are a
// courtesy and not the rule.
class DocumentListsPanel : public QWidget
{
    Q_OBJECT

public:
    DocumentListsPanel(LookupItemRepository& lookups, bool isOffice,
                       QWidget* parent = nullptr);
};
