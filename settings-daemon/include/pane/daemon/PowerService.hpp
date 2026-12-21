// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

namespace pane::daemon {

class PowerClient;
class SettingsStore;

// Session-bus policy endpoint: org.pane.Settings.Power at
// /org/pane/Settings/Power. Stores the power button and lid actions
// (settings file "power" section) and forwards them to the compositor,
// which carries them out (docs/design/Power.md).
//
// Action names: "system" (leave it to systemd-logind), "screen_off",
// "ignore". The power button offers system and screen_off; closing the
// lid offers all three. A later action such as suspend is added to the
// lists below and to the compositor's PowerAction.
class PowerService : public QObject {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.pane.Settings.Power")

public:
	// `client` may be null (tests): values are then only stored.
	PowerService(PowerClient* client, SettingsStore* store,
		QObject* parent = nullptr);

	[[nodiscard]] static QStringList powerButtonActions();
	[[nodiscard]] static QStringList lidCloseActions();

	// Pushes the stored values to the compositor (startup).
	void applyStored();

public slots:
	QString GetPowerButtonAction();
	bool SetPowerButtonAction(const QString& action);
	QString GetLidCloseAction();
	bool SetLidCloseAction(const QString& action);
	// Seconds without input before every screen turns off; 0 = never.
	uint GetScreenOffTimeout();
	bool SetScreenOffTimeout(uint seconds);
	// Seconds after every screen turns off before suspending; 0 = never.
	uint GetAutoSuspendTimeout();
	bool SetAutoSuspendTimeout(uint seconds);
	// Whether the shell top bar shows the battery percentage beside its icon.
	bool GetShowBatteryPercentage();
	bool SetShowBatteryPercentage(bool show);

signals:
	void PowerButtonActionChanged();
	void LidCloseActionChanged();
	void ScreenOffTimeoutChanged();
	void AutoSuspendTimeoutChanged();
	void ShowBatteryPercentageChanged();

private:
	PowerClient* client_;
	SettingsStore* store_;
};

} // namespace pane::daemon
