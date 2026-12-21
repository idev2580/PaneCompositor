// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QObject>

class QDBusInterface;

namespace pane::settings {

// QML-facing client for org.pane.Settings.Lock (docs/design/LockScreen.md
// 7): "lock when the screen turns off" with its delay in seconds, and the
// lock screen PIN. Setting, changing and removing the PIN need the
// account password; the daemon checks it, which can take a few seconds
// after a wrong password, so those calls are asynchronous: busy is true
// meanwhile and pinChangeFinished(error) reports the result ("" = done).
class LockSettingsClient : public QObject {
	Q_OBJECT
	Q_PROPERTY(bool available READ available NOTIFY availableChanged)
	Q_PROPERTY(bool lockAfterScreenOff READ lockAfterScreenOff NOTIFY lockAfterScreenOffChanged)
	Q_PROPERTY(int lockDelay READ lockDelay NOTIFY lockDelayChanged)
	Q_PROPERTY(bool pinSet READ pinSet NOTIFY pinSetChanged)
	Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
	explicit LockSettingsClient(QObject* parent = nullptr);

	[[nodiscard]] bool available() const { return available_; }
	[[nodiscard]] bool lockAfterScreenOff() const { return lockAfterScreenOff_; }
	[[nodiscard]] int lockDelay() const { return lockDelay_; }
	[[nodiscard]] bool pinSet() const { return pinSet_; }
	[[nodiscard]] bool busy() const { return busy_; }

	Q_INVOKABLE void refresh();
	Q_INVOKABLE bool setLockAfterScreenOff(bool enabled);
	Q_INVOKABLE bool setLockDelay(int seconds);
	Q_INVOKABLE void setPin(const QString& password, const QString& pin);
	Q_INVOKABLE void removePin(const QString& password);

signals:
	void availableChanged();
	void lockAfterScreenOffChanged();
	void lockDelayChanged();
	void pinSetChanged();
	void busyChanged();
	void pinChangeFinished(const QString& error);

private slots:
	void onDaemonChanged();
	void onServiceOwnerChanged(const QString& name, const QString& oldOwner,
		const QString& newOwner);

private:
	bool queryDaemon();
	void setAvailable(bool available);
	void setBusy(bool busy);
	void startPinCall(const QString& method, const QList<QVariant>& arguments);

	QDBusInterface* iface_{nullptr};
	bool available_{false};
	bool lockAfterScreenOff_{true};
	int lockDelay_{0};
	bool pinSet_{false};
	bool busy_{false};
};

} // namespace pane::settings
