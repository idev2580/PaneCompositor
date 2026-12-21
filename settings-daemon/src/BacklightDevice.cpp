// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/BacklightDevice.hpp"

#include "pane/daemon/BrightnessScale.hpp"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDebug>
#include <QDir>
#include <QFile>

#include <algorithm>

namespace pane::daemon {
namespace {

// Raw 0 turns some built-in panels fully off. powerdevil keeps 1 as the
// lowest backlight value (backlightbrightness.cpp knownSafeMinBrightness)
// and maps 0% of its slider onto it, so 0% is the dimmest visible level.
// A backlight with only off/on (max_brightness 1) keeps 0 as its lowest
// value; with 1 its slider would have no travel at all.
unsigned minimumRaw(unsigned max) {
	return max > 1 ? 1 : 0;
}

QString readText(const QString& path);

// Lower is better: firmware, platform, raw connected to a display, other
// raw. Same order as powerdevil (controllers/backlighthelper_linux.cpp).
int typeRank(const QString& directory) {
	const QString type = readText(directory + QStringLiteral("/type"));
	if (type == QStringLiteral("firmware")) {
		return 0;
	}
	if (type == QStringLiteral("platform")) {
		return 1;
	}
	if (type == QStringLiteral("raw")) {
		return readText(directory + QStringLiteral("/device/enabled")) ==
				QStringLiteral("enabled")
			? 2
			: 3;
	}
	return 4;
}

QString readText(const QString& path) {
	QFile file{path};
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
		return {};
	}
	return QString::fromLatin1(file.readAll()).trimmed();
}

} // namespace

BacklightDevice::BacklightDevice(QString name, QString directory)
	: name_{std::move(name)}, directory_{std::move(directory)} {}

std::optional<BacklightDevice> BacklightDevice::find(const QString& sysfsRoot) {
	const QDir root{sysfsRoot};
	std::optional<BacklightDevice> best;
	int bestRank = 4;
	// Reversed name order, as powerdevil, so acpi_video1 wins over 0.
	for (const QString& entry : root.entryList(
			 QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed)) {
		const QString directory = root.filePath(entry);
		const int rank = typeRank(directory);
		if (rank < bestRank) {
			best = BacklightDevice{entry, directory};
			bestRank = rank;
		}
	}
	return best;
}

std::optional<unsigned> BacklightDevice::readNumber(const QString& file) const {
	bool ok = false;
	const unsigned value =
		readText(directory_ + QLatin1Char('/') + file).toUInt(&ok);
	return ok ? std::optional<unsigned>{value} : std::nullopt;
}

std::optional<double> BacklightDevice::brightness() const {
	const std::optional<unsigned> max = readNumber(QStringLiteral("max_brightness"));
	const std::optional<unsigned> current = readNumber(QStringLiteral("brightness"));
	if (!max || !current) {
		return std::nullopt;
	}
	return BrightnessScale::toFraction(*current, *max, minimumRaw(*max));
}

bool BacklightDevice::setBrightness(double fraction) const {
	const std::optional<unsigned> max = readNumber(QStringLiteral("max_brightness"));
	if (!max) {
		return false;
	}
	QDBusMessage call = QDBusMessage::createMethodCall(
		QStringLiteral("org.freedesktop.login1"),
		QStringLiteral("/org/freedesktop/login1/session/auto"),
		QStringLiteral("org.freedesktop.login1.Session"),
		QStringLiteral("SetBrightness"));
	call << QStringLiteral("backlight") << name_
		 << BrightnessScale::toRaw(fraction, *max, minimumRaw(*max));
	const QDBusMessage reply = QDBusConnection::systemBus().call(call);
	if (reply.type() == QDBusMessage::ErrorMessage) {
		qWarning() << "Brightness: logind SetBrightness failed:"
				   << reply.errorMessage();
		return false;
	}
	return true;
}

} // namespace pane::daemon
