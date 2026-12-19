#include "pane/daemon/LockService.hpp"

#include "pane/daemon/SessionClient.hpp"
#include "pane/daemon/SettingsStore.hpp"
#include "pane/lockscreen/PamCheck.hpp"
#include "pane/lockscreen/PinHash.hpp"

#include <QDBusConnection>
#include <QPointer>
#include <QThread>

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
	client_->setLockAfterScreenOff(GetLockAfterScreenOff(), GetLockDelay());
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
		return tr("The PIN must be at least 4 digits.");
	}
	if (password.isEmpty()) {
		return tr("Enter your password.");
	}
	if (pinChangeRunning_) {
		return tr("Another PIN change is running.");
	}
	pinChangeRunning_ = true;
	message.setDelayedReply(true);
	QByteArray passwordBytes = password.toUtf8();
	QByteArray pinBytes = pin.toUtf8();
	QPointer<LockService> self{this};
	QThread* worker = QThread::create(
		[self, message, passwordBytes, pinBytes]() mutable {
			QString error;
			bool changed = false;
			if (!lockscreen::checkPassword(passwordBytes)) {
				error = LockService::tr("Incorrect password.");
			} else {
				const QByteArray hash = lockscreen::hashPin(pinBytes);
				if (hash.isEmpty()) {
					error = LockService::tr("Could not hash the PIN.");
				} else if (!lockscreen::writePinHash(hash, &error)) {
					error = LockService::tr("Could not save the PIN: %1")
								.arg(error);
				} else {
					changed = true;
				}
			}
			wipe(passwordBytes);
			wipe(pinBytes);
			if (!self) {
				return;
			}
			QMetaObject::invokeMethod(self.data(),
				[self, message, error, changed]() {
					if (self) {
						self->finishPinChange(message, error, changed);
					}
				},
				Qt::QueuedConnection);
		});
	connect(worker, &QThread::finished, worker, &QObject::deleteLater);
	wipe(passwordBytes);
	wipe(pinBytes);
	worker->start();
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
	QByteArray passwordBytes = password.toUtf8();
	QPointer<LockService> self{this};
	QThread* worker = QThread::create([self, message, passwordBytes]() mutable {
		QString error;
		bool changed = false;
		if (!lockscreen::checkPassword(passwordBytes)) {
			error = LockService::tr("Incorrect password.");
		} else if (!lockscreen::removePinHash(&error)) {
			error = LockService::tr("Could not remove the PIN: %1").arg(error);
		} else {
			changed = true;
		}
		wipe(passwordBytes);
		if (!self) {
			return;
		}
		QMetaObject::invokeMethod(self.data(),
			[self, message, error, changed]() {
				if (self) {
					self->finishPinChange(message, error, changed);
				}
			},
			Qt::QueuedConnection);
	});
	connect(worker, &QThread::finished, worker, &QObject::deleteLater);
	wipe(passwordBytes);
	worker->start();
	return {};
}

void LockService::finishPinChange(const QDBusMessage& message,
	const QString& error, bool changed) {
	pinChangeRunning_ = false;
	QDBusConnection::sessionBus().send(message.createReply(error));
	if (changed) {
		emit PinSetChanged();
	}
}

} // namespace pane::daemon
