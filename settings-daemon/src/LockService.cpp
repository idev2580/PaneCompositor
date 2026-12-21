// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/LockService.hpp"

#include "pane/daemon/SessionClient.hpp"
#include "pane/daemon/SettingsStore.hpp"
#include "pane/lockscreen/PamCheck.hpp"
#include "pane/lockscreen/PinHash.hpp"

#include <QDBusConnection>
#include <QThread>

#include <memory>

namespace pane::daemon {
namespace {

constexpr const char* lockAfterScreenOffKey = "lock_after_screen_off";
constexpr const char* lockDelayKey = "lock_delay";
constexpr uint maximumLockDelay = 3600;

void wipe(QByteArray& secret) {
	secret.fill('\0');
	secret.clear();
}

} // namespace

LockService::LockService(
	SessionClient* client, SettingsStore* store, QObject* parent)
	: QObject{parent}, client_{client}, store_{store} {}

void LockService::applyStored() {
	client_->setLockAfterScreenOff(!paused_ && GetLockAfterScreenOff(), GetLockDelay());
}

bool LockService::SetAutoLockPaused(bool paused) {
	if (paused == paused_) return true;
	if (!client_->setLockAfterScreenOff(!paused && GetLockAfterScreenOff(), GetLockDelay()))
		return false;
	paused_ = paused;
	emit AutoLockPausedChanged();
	return true;
}

bool LockService::GetLockAfterScreenOff() {
	return store_->lockConfig()
		.value(QString::fromLatin1(lockAfterScreenOffKey), true)
		.toBool();
}

bool LockService::SetLockAfterScreenOff(bool enabled) {
	store_->updateLockConfig(
		QVariantMap{{QString::fromLatin1(lockAfterScreenOffKey), enabled}});
	store_->save();
	applyStored();
	emit LockAfterScreenOffChanged();
	return true;
}

uint LockService::GetLockDelay() {
	return qMin(store_->lockConfig()
					.value(QString::fromLatin1(lockDelayKey), 0U)
					.toUInt(),
		maximumLockDelay);
}

bool LockService::SetLockDelay(uint seconds) {
	if (seconds > maximumLockDelay) {
		return false;
	}
	store_->updateLockConfig(
		QVariantMap{{QString::fromLatin1(lockDelayKey), seconds}});
	store_->save();
	applyStored();
	emit LockDelayChanged();
	return true;
}

bool LockService::GetPinSet() {
	return lockscreen::pinIsSet();
}

QString LockService::SetPin(const QString& password, const QString& pin,
	const QDBusMessage& message) {
	if (!lockscreen::isValidPin(pin)) {
		return tr("The PIN must be 4 to 32 digits.");
	}
	if (password.isEmpty()) {
		return tr("Enter your password.");
	}
	if (pinChangeRunning_) {
		return tr("Another PIN change is running.");
	}
	pinChangeRunning_ = true;
	message.setDelayedReply(true);
	auto result = std::make_shared<PinChangeResult>();
	// The worker owns the only copies of the secrets and wipes them.
	QThread* worker = QThread::create([result,
			passwordBytes = password.toUtf8(), pinBytes = pin.toUtf8()]()
			mutable {
		if (!lockscreen::checkPassword(passwordBytes)) {
			result->error = LockService::tr("Incorrect password");
		} else {
			const QByteArray hash = lockscreen::hashPin(pinBytes);
			QString error;
			if (hash.isEmpty()) {
				result->error = LockService::tr("Could not hash the PIN.");
			} else if (!lockscreen::writePinHash(hash, &error)) {
				result->error =
					LockService::tr("Could not save the PIN: %1").arg(error);
			} else {
				result->changed = true;
			}
		}
		wipe(passwordBytes);
		wipe(pinBytes);
	});
	finishWhenDone(worker, message, result);
	return {};
}

QString LockService::RemovePin(const QString& password,
	const QDBusMessage& message) {
	if (password.isEmpty()) {
		return tr("Enter your password.");
	}
	if (pinChangeRunning_) {
		return tr("Another PIN change is running.");
	}
	pinChangeRunning_ = true;
	message.setDelayedReply(true);
	auto result = std::make_shared<PinChangeResult>();
	QThread* worker = QThread::create(
		[result, passwordBytes = password.toUtf8()]() mutable {
			QString error;
			if (!lockscreen::checkPassword(passwordBytes)) {
				result->error = LockService::tr("Incorrect password");
			} else if (!lockscreen::removePinHash(&error)) {
				result->error =
					LockService::tr("Could not remove the PIN: %1").arg(error);
			} else {
				result->changed = true;
			}
			wipe(passwordBytes);
		});
	finishWhenDone(worker, message, result);
	return {};
}

void LockService::finishWhenDone(QThread* worker, const QDBusMessage& message,
	const std::shared_ptr<PinChangeResult>& result) {
	// Queued to this thread after the worker returned; the connection is
	// dropped if the service is gone by then.
	// Keep only an empty reply, not the decoded password and PIN of the
	// request (the reply still references the raw request until sent).
	QDBusMessage reply = message.createReply();
	connect(worker, &QThread::finished, this, [this, reply, result] {
		finishPinChange(reply, result->error, result->changed);
	});
	connect(worker, &QThread::finished, worker, &QObject::deleteLater);
	worker->start();
}

void LockService::finishPinChange(QDBusMessage reply, const QString& error,
	bool changed) {
	pinChangeRunning_ = false;
	reply << error;
	QDBusConnection::sessionBus().send(reply);
	if (changed) {
		emit PinSetChanged();
	}
}

} // namespace pane::daemon
