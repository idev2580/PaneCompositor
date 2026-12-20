#include "pane/daemon/ShellService.hpp"

#include "pane/daemon/SettingsStore.hpp"

namespace pane::daemon {
namespace {

constexpr const char* barPositionKey = "bar_position";
constexpr const char* barMonitorsKey = "bar_monitors";
constexpr const char* colorSchemeKey = "color_scheme";
constexpr const char* mainColorKey = "main_color";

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

} // namespace

ShellService::ShellService(SettingsStore* store, QObject* parent)
	: QObject{parent}, store_{store} {}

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

} // namespace pane::daemon
