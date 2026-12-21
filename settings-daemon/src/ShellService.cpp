// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/ShellService.hpp"

#include "pane/daemon/SettingsStore.hpp"

namespace pane::daemon {
namespace {

constexpr const char* barPositionKey = "bar_position";
constexpr const char* barMonitorsKey = "bar_monitors";
constexpr const char* colorSchemeKey = "color_scheme";
constexpr const char* mainColorKey = "main_color";
constexpr const char* wallpaperTypeKey = "wallpaper_type";
constexpr const char* wallpaperPathKey = "wallpaper_path";
constexpr const char* wallpaperColorKey = "wallpaper_color";
constexpr const char* wallpaperFitKey = "wallpaper_fit";
constexpr const char* defaultWallpaperColor = "#17122b";

bool isValidPosition(const QString& position) {
	return position == QStringLiteral("top") ||
		position == QStringLiteral("bottom");
}

bool isValidMonitors(const QString& monitors) {
	return monitors == QStringLiteral("all") ||
		monitors == QStringLiteral("primary");
}

bool isValidColorScheme(const QString& scheme) {
	return scheme == QStringLiteral("dark") ||
		scheme == QStringLiteral("light");
}

bool isValidMainColor(const QString& color) {
	return color == QStringLiteral("purple") ||
		color == QStringLiteral("blue");
}

bool isValidWallpaperType(const QString& type) {
	return type == QStringLiteral("color") || type == QStringLiteral("image");
}

bool isHexDigit(QChar ch) {
	const ushort code = ch.unicode();
	return (code >= '0' && code <= '9') || (code >= 'a' && code <= 'f') ||
		(code >= 'A' && code <= 'F');
}

bool isValidWallpaperColor(const QString& color) {
	if (color.size() != 7 || color[0] != QLatin1Char('#')) {
		return false;
	}
	for (qsizetype i = 1; i < color.size(); ++i) {
		if (!isHexDigit(color[i])) {
			return false;
		}
	}
	return true;
}

bool isValidWallpaperFit(const QString& fit) {
	return fit == QStringLiteral("cover") || fit == QStringLiteral("contain") ||
		fit == QStringLiteral("stretch") || fit == QStringLiteral("center") ||
		fit == QStringLiteral("tile");
}

} // namespace

ShellService::ShellService(SettingsStore* store, QObject* parent)
	: QObject{parent}, store_{store} {}

QVariantMap ShellService::GetPanelTransparency() {
	const auto config = store_->shellConfig();
	return {{"launcher", config.value("launcher_transparency", 12)},
		{"controls", config.value("controls_transparency", 12)}};
}

bool ShellService::SetPanelTransparency(const QString& panel, int percent) {
	if ((panel != "launcher" && panel != "controls") || percent < 0 || percent > 100)
		return false;
	store_->updateShellConfig({{panel + "_transparency", percent}});
	store_->save();
	emit PanelTransparencyChanged();
	return true;
}

QString ShellService::GetBarPosition() {
	return store_->shellConfig()
		.value(QString::fromLatin1(barPositionKey), QStringLiteral("top"))
		.toString();
}

bool ShellService::SetBarPosition(const QString& position) {
	if (!isValidPosition(position)) {
		return false;
	}
	store_->updateShellConfig(
		QVariantMap{{QString::fromLatin1(barPositionKey), position}});
	store_->save();
	emit BarPositionChanged();
	return true;
}

QString ShellService::GetBarMonitors() {
	return store_->shellConfig()
		.value(QString::fromLatin1(barMonitorsKey), QStringLiteral("primary"))
		.toString();
}

bool ShellService::SetBarMonitors(const QString& monitors) {
	if (!isValidMonitors(monitors)) {
		return false;
	}
	store_->updateShellConfig(
		QVariantMap{{QString::fromLatin1(barMonitorsKey), monitors}});
	store_->save();
	emit BarMonitorsChanged();
	return true;
}

QString ShellService::GetColorScheme() {
	const QString scheme = store_->shellConfig()
		.value(QString::fromLatin1(colorSchemeKey), QStringLiteral("dark"))
		.toString();
	// A hand-edited file may hold anything; the shell only knows these two.
	return isValidColorScheme(scheme) ? scheme : QStringLiteral("dark");
}

bool ShellService::SetColorScheme(const QString& scheme) {
	if (!isValidColorScheme(scheme)) {
		return false;
	}
	// The same value again changes nothing: no save, no change signal
	// (each one makes the shell, settings app and polkit agent re-read).
	if (store_->shellConfig().value(QString::fromLatin1(colorSchemeKey)).toString() == scheme) {
		return true;
	}
	store_->updateShellConfig(
		QVariantMap{{QString::fromLatin1(colorSchemeKey), scheme}});
	store_->save();
	emit ColorSchemeChanged();
	return true;
}

QString ShellService::GetMainColor() {
	const QString color = store_->shellConfig()
		.value(QString::fromLatin1(mainColorKey), QStringLiteral("purple"))
		.toString();
	return isValidMainColor(color) ? color : QStringLiteral("purple");
}

bool ShellService::SetMainColor(const QString& color) {
	if (!isValidMainColor(color)) {
		return false;
	}
	// The same value again changes nothing: no save, no change signal
	// (each one makes the shell, settings app and polkit agent re-read).
	if (store_->shellConfig().value(QString::fromLatin1(mainColorKey)).toString() == color) {
		return true;
	}
	store_->updateShellConfig(
		QVariantMap{{QString::fromLatin1(mainColorKey), color}});
	store_->save();
	emit MainColorChanged();
	return true;
}

QString ShellService::GetWallpaperType() {
	const QString type = store_->shellConfig()
		.value(QString::fromLatin1(wallpaperTypeKey), QStringLiteral("color"))
		.toString();
	return isValidWallpaperType(type) ? type : QStringLiteral("color");
}

bool ShellService::SetWallpaperType(const QString& type) {
	if (!isValidWallpaperType(type)) {
		return false;
	}
	if (store_->shellConfig()
			.value(QString::fromLatin1(wallpaperTypeKey))
			.toString() == type) {
		return true;
	}
	store_->updateShellConfig(
		QVariantMap{{QString::fromLatin1(wallpaperTypeKey), type}});
	store_->save();
	emit WallpaperChanged();
	return true;
}

QString ShellService::GetWallpaperPath() {
	return store_->shellConfig()
		.value(QString::fromLatin1(wallpaperPathKey), QString{})
		.toString();
}

bool ShellService::SetWallpaperPath(const QString& path) {
	if (store_->shellConfig().contains(QString::fromLatin1(wallpaperPathKey)) &&
		store_->shellConfig()
			.value(QString::fromLatin1(wallpaperPathKey))
			.toString() == path) {
		return true;
	}
	store_->updateShellConfig(
		QVariantMap{{QString::fromLatin1(wallpaperPathKey), path}});
	store_->save();
	emit WallpaperChanged();
	return true;
}

QString ShellService::GetWallpaperColor() {
	const QString color = store_->shellConfig()
		.value(QString::fromLatin1(wallpaperColorKey),
			QString::fromLatin1(defaultWallpaperColor))
		.toString();
	return isValidWallpaperColor(color)
		? color.toLower()
		: QString::fromLatin1(defaultWallpaperColor);
}

bool ShellService::SetWallpaperColor(const QString& color) {
	if (!isValidWallpaperColor(color)) {
		return false;
	}
	const QString normalized = color.toLower();
	if (store_->shellConfig()
			.value(QString::fromLatin1(wallpaperColorKey))
			.toString() == normalized) {
		return true;
	}
	store_->updateShellConfig(
		QVariantMap{{QString::fromLatin1(wallpaperColorKey), normalized}});
	store_->save();
	emit WallpaperChanged();
	return true;
}

QString ShellService::GetWallpaperFit() {
	const QString fit = store_->shellConfig()
		.value(QString::fromLatin1(wallpaperFitKey), QStringLiteral("cover"))
		.toString();
	return isValidWallpaperFit(fit) ? fit : QStringLiteral("cover");
}

bool ShellService::SetWallpaperFit(const QString& fit) {
	if (!isValidWallpaperFit(fit)) {
		return false;
	}
	if (store_->shellConfig()
			.value(QString::fromLatin1(wallpaperFitKey))
			.toString() == fit) {
		return true;
	}
	store_->updateShellConfig(
		QVariantMap{{QString::fromLatin1(wallpaperFitKey), fit}});
	store_->save();
	emit WallpaperChanged();
	return true;
}

} // namespace pane::daemon
