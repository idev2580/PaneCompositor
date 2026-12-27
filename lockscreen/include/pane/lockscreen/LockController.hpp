// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/lockscreen/LockStatus.hpp"
#include <QObject>
#include <QString>
#include <QUrl>

namespace pane::lockscreen {

// What every lock window shows and does (docs/design/LockScreen.md 3):
// the user, the unlock mode and the answer of the last check. With a PIN
// set, the PIN mode comes first and the password mode is one tap away;
// without a PIN only the password mode exists (answer 3).
class LockController final : public QObject {
	Q_OBJECT
	Q_PROPERTY(LockStatus* status READ status CONSTANT)
	Q_PROPERTY(QString userName READ userName CONSTANT)
	Q_PROPERTY(QUrl userIcon READ userIcon CONSTANT)
	Q_PROPERTY(bool pinAvailable READ pinAvailable NOTIFY pinAvailableChanged)
	Q_PROPERTY(QString mode READ mode NOTIFY modeChanged)
	Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
	Q_PROPERTY(QString error READ error NOTIFY errorChanged)
	Q_PROPERTY(int attempt READ attempt NOTIFY attemptChanged)

public:
	explicit LockController(QObject* parent = nullptr);
	LockStatus* status() { return &status_; }

	[[nodiscard]] QString userName() const;
	[[nodiscard]] QUrl userIcon() const;
	[[nodiscard]] bool pinAvailable() const noexcept { return pinAvailable_; }
	[[nodiscard]] QString mode() const { return mode_; }
	[[nodiscard]] bool busy() const noexcept { return busy_; }
	[[nodiscard]] QString error() const { return error_; }
	// Counts finished checks, so every window can clear its field.
	[[nodiscard]] int attempt() const noexcept { return attempt_; }

	// "pin" or "password". "pin" only when a PIN is set.
	Q_INVOKABLE void setMode(const QString& mode);
	// Checks `secret` in the current mode, off the GUI thread.
	Q_INVOKABLE void submit(const QString& secret);

Q_SIGNALS:
	void pinAvailableChanged();
	void modeChanged();
	void busyChanged();
	void errorChanged();
	void attemptChanged();
	void unlockRequested();

private:
	void finishCheck(bool accepted);
	void setError(const QString& error);

	LockStatus status_{this};
	bool pinAvailable_{false};
	QString mode_;
	bool busy_{false};
	QString error_;
	int attempt_{0};
};

} // namespace pane::lockscreen
