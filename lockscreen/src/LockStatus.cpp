// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/lockscreen/LockStatus.hpp"

#include "../../common/LockWallpaper.hpp"
#include <QColor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QFileInfo>

namespace pane::lockscreen {
namespace {
const QString service = QStringLiteral("org.pane.Settings");
const QString path = QStringLiteral("/org/pane/Settings/");
const QString shell = QStringLiteral("Shell");
const QString batteryName = QStringLiteral("Battery");

// A slow settings daemon must never delay locking or authentication.
template<typename T, typename Callback>
void query(QObject* owner, const QString& group, const QString& method, Callback callback) {
	auto message = QDBusMessage::createMethodCall(service, path + group,
		service + "." + group, method);
	auto* watcher = new QDBusPendingCallWatcher(
		QDBusConnection::sessionBus().asyncCall(message, 3000), owner);
	QObject::connect(watcher, &QDBusPendingCallWatcher::finished, owner,
		[callback](QDBusPendingCallWatcher* call) {
			QDBusPendingReply<T> reply = *call;
			call->deleteLater();
			callback(reply.isError() ? T{} : reply.value());
		});
}
}

LockStatus::LockStatus(QObject* parent) : QObject{parent} {
	connect(&wallpaperWatcher_, &QFileSystemWatcher::fileChanged, this, [this] {
		// Hide the previous generation immediately, even on same-path rewrites.
		wallpaper_["Path"] = QUrl{};
		Q_EMIT wallpaperChanged();
		refreshWallpaper();
	});
	auto bus = QDBusConnection::sessionBus();
	bus.connect(service, path + shell, service + ".Shell", "WallpaperChanged",
		this, SLOT(refreshWallpaper()));
	bus.connect(service, path + shell, service + ".Shell", "ColorSchemeChanged",
		this, SLOT(refreshColorScheme()));
	bus.connect(service, path + shell, service + ".Shell", "MainColorChanged",
		this, SLOT(refreshMainColor()));
	bus.connect(service, path + batteryName, service + ".Battery", "StateChanged",
		this, SLOT(refreshBattery()));
	auto* watcher = new QDBusServiceWatcher(service, bus,
		QDBusServiceWatcher::WatchForOwnerChange, this);
	connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, [this] {
		refreshBattery();
		refreshWallpaper();
		refreshColorScheme();
		refreshMainColor();
	});
	refreshBattery();
	refreshWallpaper();
	refreshColorScheme();
	refreshMainColor();
}

void LockStatus::refreshBattery() {
	query<QVariantMap>(this, batteryName, "GetState",
		[this, request = ++batteryRequest_](const QVariantMap& state) {
			if (request != batteryRequest_) return;
			bool ok = false;
			const double value = state.value("percentage").toDouble(&ok);
			battery_ = state.value("present").toBool() && ok && value >= 0 && value <= 100
				? qRound(value) : -1;
			Q_EMIT batteryChanged();
		});
}

QUrl LockStatus::wallpaperSource(const QUrl& source, const QString& fit, QSize size) const {
	const QString path = lockWallpaper::pathFor(source.toLocalFile(), fit, size);
	return lockWallpaper::available(path) ? QUrl::fromLocalFile(path) : source;
}

void LockStatus::refreshWallpaper() {
	const auto request = ++wallpaperRequest_;
	pendingWallpaper_.clear();
	for (const QString& key : QStringList{"Type", "Path", "Color", "Fit"}) {
		query<QString>(this, shell, "GetWallpaper" + key,
			[this, request, key](const QString& value) {
				if (request != wallpaperRequest_) return;
				if (key == "Path") {
					const QFileInfo file{value};
					pendingWallpaper_[key] = file.isAbsolute() && file.isFile() && file.isReadable()
						? QUrl::fromLocalFile(value) : QUrl{};
				} else if (key == "Color") {
					const QColor color{value};
					pendingWallpaper_[key] = color.isValid() ? color.name() : QStringLiteral("#17122b");
				} else {
					pendingWallpaper_[key] = value;
				}
				// Publish one complete snapshot, never a new path with the old fit.
				if (pendingWallpaper_.size() == 4 && pendingWallpaper_ != wallpaper_) {
					wallpaper_ = pendingWallpaper_;
					const auto watched = wallpaperWatcher_.files();
					if (!watched.isEmpty()) wallpaperWatcher_.removePaths(watched);
					const auto source = wallpaper_["Path"].toUrl().toLocalFile();
					if (wallpaper_["Type"] == "image" && !source.isEmpty())
						wallpaperWatcher_.addPath(source);
					Q_EMIT wallpaperChanged();
				}
			});
	}
}

void LockStatus::refreshColorScheme() {
	query<QString>(this, shell, "GetColorScheme",
		[this, request = ++colorSchemeRequest_](const QString& value) {
			if (request != colorSchemeRequest_) return;
			const QString next = value == QStringLiteral("light")
				? QStringLiteral("light") : QStringLiteral("dark");
			if (next == colorScheme_) return;
			colorScheme_ = next;
			Q_EMIT colorSchemeChanged();
		});
}

void LockStatus::refreshMainColor() {
	query<QString>(this, shell, "GetMainColor",
		[this, request = ++mainColorRequest_](const QString& value) {
			if (request != mainColorRequest_) return;
			const QString next = value == QStringLiteral("blue")
				? QStringLiteral("blue") : QStringLiteral("purple");
			if (next == mainColor_) return;
			mainColor_ = next;
			Q_EMIT mainColorChanged();
		});
}

} // namespace pane::lockscreen
