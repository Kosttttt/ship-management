#pragma once

#include <QString>
#include <QWidget>

class VesselRepository;
class QComboBox;
class QLabel;

// "Vessel: V TRE ▾" in the window header (CLAUDE.md §3,
// documents-layout-spec.md §2.2).
//
// Split from MainWindow, which went past the size guideline when the sidebar
// became a header row (CLAUDE.md §9). The seam is a real one: this knows
// which vessels there are and which is chosen, and the window knows what to
// do about it.
//
// OFFICE only — a vessel installation has only itself, so the window does not
// build one at all. Which *sections* show it is the window's business too,
// through IModule::usesVesselSelector().
class VesselSelectorBar : public QWidget
{
    Q_OBJECT

public:
    VesselSelectorBar(VesselRepository& vessels, QWidget* parent = nullptr);

    // Re-reads the fleet, keeping the current selection **by id** — by id
    // rather than by position, because inserting a vessel shifts where the
    // others sit alphabetically (certificate-crud-spec §8.1, where the defect
    // was that nothing told the selector at all).
    void refresh();

    // Chooses one, for the attention list's drill-down. Does nothing when
    // that vessel is not in the list.
    void select(const QString& vesselId);

    QString selectedVesselId() const;

signals:
    // The selection changed, or the fleet was re-read under it. Carries an
    // empty id when nothing is selected, which is a real state: opening
    // Certificates before choosing shows a prompt rather than one vessel's
    // data picked on somebody's behalf (certificate-crud-spec §3).
    void vesselChanged(const QString& vesselId);

private:
    VesselRepository& m_vessels;
    QLabel*           m_label    = nullptr;
    QComboBox*        m_selector = nullptr;
};
