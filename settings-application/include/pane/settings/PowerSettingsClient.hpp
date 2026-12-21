// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QObject>
#include <QString>

class QDBusInterface;

namespace pane::settings {

// QML-facing client for org.pane.Settings.Power on the session bus:
// what the power button and closing the laptop lid do. When the daemon
// is missing, available is false and the last known values are kept.
class PowerSettingsClient : public QObject {
	Q_OBJECT
	Q_PROPERTY(QString powerButtonAction READ powerButtonAction NOTIFY
			powerButtonActionChanged)
	Q_PROPERTY(QString lidCloseAction READ lidCloseAction NOTIFY
			lidCloseActionChanged)
	// Seconds without input before every screen turns off; 0 = never.
	Q_PROPERTY(uint screenOffTimeout READ screenOffTimeout NOTIFY
			screenOffTimeoutChanged)
	Q_PROPERTY(bool available READ available NOTIFY availableChanged)

public:
	explicit PowerSettingsClient(QObject* parent = nullptr);

	[[nodiscard]] QString powerButtonAction() const {
		return powerButtonAction_;
	}
	[[nodiscard]] QString lidCloseAction() const { return lidCloseAction_; }
	[[nodiscard]] uint screenOffTimeout() const { return screenOffTimeout_; }
	[[nodiscard]] bool available() const { return available_; }

	Q_INVOKABLE void refresh();
	Q_INVOKABLE bool setPowerButtonAction(const QString& action);
	Q_INVOKABLE bool setLidCloseAction(const QString& action);
	Q_INVOKABLE bool setScreenOffTimeout(uint seconds);

signals:
	void powerButtonActionChanged();
	void lidCloseActionChanged();
	void screenOffTimeoutChanged();
	void availableChanged();

private slots:
	void onDaemonChanged();
	void onServiceOwnerChanged(const QString& name, const QString& oldOwner,
		const QString& newOwner);

private:
	bool queryDaemon();
	void setAvailable(bool available);

	QDBusInterface* iface_{nullptr};
	QString powerButtonAction_{QStringLiteral("system")};
	QString lidCloseAction_{QStringLiteral("system")};
	uint screenOffTimeout_{0};
	bool available_{false};
};

} // namespace pane::settings
