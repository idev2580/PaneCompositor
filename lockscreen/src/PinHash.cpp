// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/lockscreen/PinHash.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

#include <crypt.h>

#include <cstdlib>
#include <cstring>
#include <atomic>
#include <memory>
#include <sys/stat.h>
#include <unistd.h>

namespace pane::lockscreen {
namespace {

constexpr qsizetype minimumPinLength = 4;
constexpr qsizetype maximumPinLength = 32;
constexpr qint64 maximumHashSize = 512;

// crypt_rn(3) result for `phrase` with `setting`, or empty on failure.
QByteArray cryptWith(const QByteArray& phrase, const QByteArray& setting) {
	auto data = std::make_unique<crypt_data>();
	std::memset(data.get(), 0, sizeof(crypt_data));
	const char* result = crypt_rn(phrase.constData(), setting.constData(),
		data.get(), static_cast<int>(sizeof(crypt_data)));
	QByteArray hash = result ? QByteArray{result} : QByteArray{};
	std::memset(data.get(), 0, sizeof(crypt_data));
	// A failed hash starts with '*' (crypt(3)); never treat it as valid.
	if (hash.isEmpty() || hash.startsWith('*')) {
		return {};
	}
	return hash;
}

} // namespace

QString pinFilePath() {
	return QDir{QStandardPaths::writableLocation(
		QStandardPaths::GenericConfigLocation)}
		.filePath(QStringLiteral("pane/lockscreen-pin"));
}

bool isValidPin(const QString& pin) {
	if (pin.size() < minimumPinLength || pin.size() > maximumPinLength) {
		return false;
	}
	for (const QChar character : pin) {
		if (character < QLatin1Char('0') || character > QLatin1Char('9')) {
			return false;
		}
	}
	return true;
}

QByteArray hashPin(const QByteArray& pin) {
	// Null random bytes: the salt comes from the operating system.
	std::unique_ptr<char, decltype(&std::free)> setting{
		crypt_gensalt_ra("$y$", 0, nullptr, 0), &std::free};
	if (!setting) {
		return {};
	}
	return cryptWith(pin, QByteArray{setting.get()});
}

bool verifyPin(const QByteArray& pin, const QByteArray& hash) {
	if (hash.isEmpty()) {
		return false;
	}
	const QByteArray computed = cryptWith(pin, hash);
	if (computed.size() != hash.size()) {
		return false;
	}
	unsigned char difference = 0;
	for (qsizetype index = 0; index < hash.size(); ++index) {
		difference = static_cast<unsigned char>(difference |
			(static_cast<unsigned char>(computed[index]) ^
				static_cast<unsigned char>(hash[index])));
	}
	return difference == 0;
}

QByteArray readPinHash() {
	QFile file{pinFilePath()};
	if (!file.open(QIODevice::ReadOnly) || file.size() > maximumHashSize) {
		return {};
	}
	// Only a file of our own that nobody else can read or write: another
	// account must not be able to plant a hash of a PIN it knows.
	struct stat status{};
	if (::fstat(file.handle(), &status) != 0 || status.st_uid != ::getuid() ||
			(status.st_mode & 077) != 0 || !S_ISREG(status.st_mode)) {
		static std::atomic_flag warned;
		if (!warned.test_and_set(std::memory_order_relaxed)) {
			qWarning("Ignoring %s: it must be a 0600 file of this user",
				qPrintable(file.fileName()));
		}
		return {};
	}
	const QByteArray hash = file.readAll().trimmed();
	// Only strong crypt(5) methods; DES, MD5 and the like are refused.
	for (const char* prefix : {"$y$", "$gy$", "$7$", "$2b$", "$6$", "$5$"}) {
		if (hash.startsWith(prefix)) {
			return hash;
		}
	}
	static std::atomic_flag warned;
	if (!warned.test_and_set(std::memory_order_relaxed)) {
		qWarning("Ignoring %s: unsupported hash method",
			qPrintable(file.fileName()));
	}
	return {};
}

bool pinIsSet() {
	return !readPinHash().isEmpty();
}

bool writePinHash(const QByteArray& hash, QString* error) {
	const QString path = pinFilePath();
	if (!QDir{}.mkpath(QFileInfo{path}.absolutePath())) {
		if (error) {
			*error = QStringLiteral("Cannot create %1")
				.arg(QFileInfo{path}.absolutePath());
		}
		return false;
	}
	QSaveFile file{path};
	if (!file.open(QIODevice::WriteOnly)) {
		if (error) {
			*error = file.errorString();
		}
		return false;
	}
	// QSaveFile writes a temporary file first: restrict it before writing
	// the hash, so the hash is never in a file others can read.
	if (!file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner) ||
		file.write(hash + '\n') != hash.size() + 1 || !file.commit()) {
		if (error) {
			*error = file.errorString();
		}
		file.cancelWriting();
		return false;
	}
	return true;
}

bool removePinHash(QString* error) {
	QFile file{pinFilePath()};
	if (!file.exists() || file.remove()) {
		return true;
	}
	if (error) {
		*error = file.errorString();
	}
	return false;
}

} // namespace pane::lockscreen
