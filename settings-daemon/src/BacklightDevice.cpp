#include "pane/daemon/BacklightDevice.hpp"

#include "pane/daemon/BrightnessScale.hpp"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDebug>
#include <QDir>
#include <QFile>

namespace pane::daemon {
namespace {

int typeRank(const QString& type) {
	if (type == QStringLiteral("firmware")) {
		return 0;
	}
	if (type == QStringLiteral("platform")) {
		return 1;
	}
	if (type == QStringLiteral("raw")) {
		return 2;
	}
	return 3;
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
	for (const QString& entry :
		root.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
		const QString directory = root.filePath(entry);
		const int rank = typeRank(readText(directory + QStringLiteral("/type")));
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
	return BrightnessScale::toFraction(*current, *max);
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
		 << BrightnessScale::toRaw(fraction, *max);
	const QDBusMessage reply = QDBusConnection::systemBus().call(call);
	if (reply.type() == QDBusMessage::ErrorMessage) {
		qWarning() << "Brightness: logind SetBrightness failed:"
				   << reply.errorMessage();
		return false;
	}
	return true;
}

} // namespace pane::daemon
