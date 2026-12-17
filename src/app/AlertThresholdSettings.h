#pragma once

#include <QString>
#include <QWidget>

class AppSettingRepository;
class QLabel;
class QPushButton;
class QSpinBox;

// The **Alerts** tab of Settings (settings-app-setting-spec §6,
// step4-followups-spec.md §3): how far ahead the certificate list warns.
//
// Its own widget, like the three sections beside it, because §3 turns
// Settings into a tab host and each tab is a page of its own. It is also the
// one tab with a **Save** button: a threshold is a number waiting to be
// saved, while choosing a folder or adding a vessel type is written the
// moment it is done. §3 is explicit that Save and Discard changes belong only
// to the thresholds.
class AlertThresholdSettings : public QWidget
{
    Q_OBJECT

public:
    explicit AlertThresholdSettings(AppSettingRepository& settings, QWidget* parent = nullptr);

    // Re-reads the stored row into the form. Also what Discard changes does.
    void reload();

private:
    void save();

    // The three values must stay strictly increasing. The Save button follows
    // this, so the invalid combination is never something a user can submit —
    // the repository's own check stays as the backstop.
    void updateValidity();
    bool isValid() const;

    AppSettingRepository& m_settings;

    QSpinBox* m_criticalSpin     = nullptr;
    QSpinBox* m_expiringSoonSpin = nullptr;
    QSpinBox* m_dueSoonSpin      = nullptr;

    // certificate-updates-spec.md §3. Not part of the strictly-increasing
    // chain above: it answers a different question, and its own rule is
    // "1-365, and not more than Due soon".
    QSpinBox* m_surveyClosingSpin = nullptr;


    QLabel*      m_hintLabel   = nullptr;
    QLabel*      m_statusLabel = nullptr;
    QPushButton* m_saveButton  = nullptr;

    QString m_settingId;
};
