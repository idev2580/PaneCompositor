#include "pane/lockscreen/LockController.hpp"

#include "pane/lockscreen/PamCheck.hpp"
#include "pane/lockscreen/PinHash.hpp"

#include <QDir>
#include <QFileInfo>
#include <QThread>

#include <atomic>
#include <memory>
#include <vector>

#include <pwd.h>
#include <unistd.h>

namespace pane::lockscreen {
namespace {

void wipe(QByteArray& secret) {
	secret.fill('\0');
	secret.clear();
}

} // namespace

LockController::LockController(QObject* parent)
	: QObject{parent}, pinAvailable_{pinIsSet()},
	  mode_{pinAvailable_ ? QStringLiteral("pin") : QStringLiteral("password")} {}

QString LockController::userName() const {
	// getpwuid_r: the password check reads the passwd database on its own
	// thread at the same time.
	passwd entry{};
	passwd* user = nullptr;
	std::vector<char> buffer(16384);
	if (::getpwuid_r(::getuid(), &entry, buffer.data(), buffer.size(),
			&user) == 0 && user && user->pw_name) {
		return QString::fromLocal8Bit(user->pw_name);
	}
	return qEnvironmentVariable("USER");
}

QUrl LockController::userIcon() const {
	// Where KDE and AccountsService keep the account picture.
	const QStringList candidates{
		QDir::home().filePath(QStringLiteral(".face.icon")),
		QDir::home().filePath(QStringLiteral(".face")),
		QStringLiteral("/var/lib/AccountsService/icons/") + userName(),
	};
	for (const QString& path : candidates) {
		if (QFileInfo{path}.isReadable() && QFileInfo{path}.isFile()) {
			return QUrl::fromLocalFile(path);
		}
	}
	return {};
}

void LockController::setMode(const QString& mode) {
	const QString next = mode == QLatin1String("pin") && pinAvailable_
		? QStringLiteral("pin")
		: QStringLiteral("password");
	if (busy_ || next == mode_) {
		return;
	}
	mode_ = next;
	setError({});
	Q_EMIT modeChanged();
}

void LockController::submit(const QString& secret) {
	if (busy_ || secret.isEmpty()) {
		return;
	}
	const bool pinMode = mode_ == QLatin1String("pin");
	if (pinMode && !isValidPin(secret)) {
		setError(tr("Incorrect PIN"));
		++attempt_;
		Q_EMIT attemptChanged();
		return;
	}
	busy_ = true;
	Q_EMIT busyChanged();
	setError({});
	// The worker owns the only copy of the bytes and wipes it.
	auto result = std::make_shared<std::atomic_bool>(false);
	QThread* worker = QThread::create(
		[result, pinMode, bytes = secret.toUtf8()]() mutable {
			const bool accepted = pinMode ? verifyPin(bytes, readPinHash())
										  : checkPassword(bytes);
			wipe(bytes);
			result->store(accepted);
		});
	// Queued to this thread; dropped if the controller is gone by then.
	connect(worker, &QThread::finished, this,
		[this, result] { finishCheck(result->load()); });
	connect(worker, &QThread::finished, worker, &QObject::deleteLater);
	worker->start();
}

void LockController::finishCheck(bool accepted) {
	busy_ = false;
	Q_EMIT busyChanged();
	++attempt_;
	Q_EMIT attemptChanged();
	if (accepted) {
		Q_EMIT unlockRequested();
		return;
	}
	setError(mode_ == QLatin1String("pin") ? tr("Incorrect PIN")
										   : tr("Incorrect password"));
}

void LockController::setError(const QString& error) {
	if (error_ == error) {
		return;
	}
	error_ = error;
	Q_EMIT errorChanged();
}

} // namespace pane::lockscreen
