// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QObject>
#include <QVariantMap>

namespace pane::daemon {

class SettingsStore;

// Session-bus policy endpoint: org.pane.Settings.Shell at
// /org/pane/Settings/Shell. Every change is stored first; the shell
// applies it live by watching the change signals. The settings app and
// the polkit agent also read the colour scheme and main colour, and the
// daemon forwards those two to the compositor (Daemon::applyStoredColors)
// for the maximize preview.
class ShellService : public QObject {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.pane.Settings.Shell")

public:
	explicit ShellService(SettingsStore* store, QObject* parent = nullptr);

public slots:
	QVariantMap GetPanelTransparency();
	bool SetPanelTransparency(const QString& panel, int percent);
	QString GetBarPosition();
	bool SetBarPosition(const QString& position);
	QString GetBarMonitors();
	bool SetBarMonitors(const QString& monitors);
	// "dark" or "light": the shell colour scheme (requirement 23).
	QString GetColorScheme();
	bool SetColorScheme(const QString& scheme);
	// "purple" (default) or "blue": the main colour of the scheme.
	QString GetMainColor();
	bool SetMainColor(const QString& color);
	// "color" (default) or "image": desktop background mode.
	QString GetWallpaperType();
	bool SetWallpaperType(const QString& type);
	// Local image file path used when wallpaper type is "image".
	QString GetWallpaperPath();
	bool SetWallpaperPath(const QString& path);
	// "#rrggbb" solid background colour (also fallback behind image).
	QString GetWallpaperColor();
	bool SetWallpaperColor(const QString& color);
	// "cover" (default), "contain", "stretch", "center", or "tile".
	QString GetWallpaperFit();
	bool SetWallpaperFit(const QString& fit);

signals:
	void PanelTransparencyChanged();
	void BarPositionChanged();
	void BarMonitorsChanged();
	void ColorSchemeChanged();
	void MainColorChanged();
	void WallpaperChanged();

private:
	SettingsStore* store_;
};

} // namespace pane::daemon
