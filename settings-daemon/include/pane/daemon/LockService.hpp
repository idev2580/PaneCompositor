// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QDBusMessage>
#include <QObject>
#include <QString>

#include <memory>

class QThread;

namespace pane::daemon {

class SessionClient;
class SettingsStore;

// org.pane.Settings.Lock at /org/pane/Settings/Lock: the lock screen
// settings (docs/design/LockScreen.md 7).
//  - "Lock when the screen turns off" with its delay in seconds (answers
//    4, 9 and the decision "하나로: 켜면 꺼진 뒤 N초에 잠금"): stored in
//    the "lock" section and applied to the compositor
//    (org.pane.Compositor.Session.SetLockAfterScreenOff).
//  - The PIN: set, changed or removed only with the account password
//    (answer 3), digits only and at least 4 of them (answer 4). Only its
//    hash is stored (pane-lockscreen's PinHash). The password check runs
//    off the daemon thread; the D-Bus reply is sent when it ends.
class LockService : public QObject {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.pane.Settings.Lock")

public:
	LockService(SessionClient* client, SettingsStore* store,
		QObject* parent = nullptr);

	// Sends the stored setting to the compositor.
	void applyStored();

public slots:
	bool GetAutoLockPaused() const { return paused_; }
	bool SetAutoLockPaused(bool paused);
	bool GetLockAfterScreenOff();
	bool SetLockAfterScreenOff(bool enabled);
	uint GetLockDelay();
	bool SetLockDelay(uint seconds);
	bool GetPinSet();
	// Both return "" on success, otherwise a message for the user.
	QString SetPin(const QString& password, const QString& pin,
		const QDBusMessage& message);
	QString RemovePin(const QString& password, const QDBusMessage& message);

signals:
	void AutoLockPausedChanged();
	void LockAfterScreenOffChanged();
	void LockDelayChanged();
	void PinSetChanged();

private:
	struct PinChangeResult {
		QString error;
		bool changed{false};
	};
	void finishWhenDone(QThread* worker, const QDBusMessage& message,
		const std::shared_ptr<PinChangeResult>& result);
	void finishPinChange(QDBusMessage reply, const QString& error,
		bool changed);

	SessionClient* client_;
	SettingsStore* store_;
	bool paused_{false};
	bool pinChangeRunning_{false};
};

} // namespace pane::daemon
