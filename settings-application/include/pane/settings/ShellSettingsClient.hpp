// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QVariantMap>

#include <QObject>
#include <QUrl>

class QDBusInterface;

namespace pane::settings {

// QML-facing client for org.pane.Settings.Shell on the session bus.
// Controls the shell top bar (its screen edge and whether it spans all
// monitors or the primary one) and the colour scheme (dark/light and the
// main colour, purple or blue). When the daemon is missing, available is
// false and the last known values are kept for display.
class ShellSettingsClient : public QObject {
	Q_OBJECT
	Q_PROPERTY(QVariantMap transparency READ transparency NOTIFY transparencyChanged)
	Q_PROPERTY(QString barPosition READ barPosition NOTIFY barPositionChanged)
	Q_PROPERTY(QString barMonitors READ barMonitors NOTIFY barMonitorsChanged)
	Q_PROPERTY(QString colorScheme READ colorScheme NOTIFY colorSchemeChanged)
	Q_PROPERTY(QString mainColor READ mainColor NOTIFY mainColorChanged)
	Q_PROPERTY(QString wallpaperType READ wallpaperType NOTIFY wallpaperChanged)
	Q_PROPERTY(QString wallpaperPath READ wallpaperPath NOTIFY wallpaperChanged)
	Q_PROPERTY(QUrl wallpaperSource READ wallpaperSource NOTIFY wallpaperChanged)
	Q_PROPERTY(QString wallpaperColor READ wallpaperColor NOTIFY wallpaperChanged)
	Q_PROPERTY(QString wallpaperFit READ wallpaperFit NOTIFY wallpaperChanged)
	Q_PROPERTY(bool available READ available NOTIFY availableChanged)

public:
	Q_INVOKABLE bool setTransparency(const QString& panel, int percent);
	QVariantMap transparency() const { return transparency_; }
	explicit ShellSettingsClient(QObject* parent = nullptr);

	[[nodiscard]] QString barPosition() const { return barPosition_; }
	[[nodiscard]] QString barMonitors() const { return barMonitors_; }
	[[nodiscard]] QString colorScheme() const { return colorScheme_; }
	[[nodiscard]] QString mainColor() const { return mainColor_; }
	[[nodiscard]] QString wallpaperType() const { return wallpaperType_; }
	[[nodiscard]] QString wallpaperPath() const { return wallpaperPath_; }
	[[nodiscard]] QUrl wallpaperSource() const;
	[[nodiscard]] QString wallpaperColor() const { return wallpaperColor_; }
	[[nodiscard]] QString wallpaperFit() const { return wallpaperFit_; }
	[[nodiscard]] bool available() const { return available_; }

	Q_INVOKABLE void refresh();
	Q_INVOKABLE bool setBarPosition(const QString& position);
	Q_INVOKABLE bool setBarMonitors(const QString& monitors);
	Q_INVOKABLE bool setColorScheme(const QString& scheme);
	Q_INVOKABLE bool setMainColor(const QString& color);
	Q_INVOKABLE bool setWallpaperType(const QString& type);
	Q_INVOKABLE bool setWallpaperPath(const QString& path);
	Q_INVOKABLE bool setWallpaperUrl(const QUrl& url);
	Q_INVOKABLE bool setWallpaperColor(const QString& color);
	Q_INVOKABLE bool setWallpaperFit(const QString& fit);

signals:
	void transparencyChanged();
	void barPositionChanged();
	void barMonitorsChanged();
	void colorSchemeChanged();
	void mainColorChanged();
	void wallpaperChanged();
	void availableChanged();

private slots:
	void onDaemonChanged();
	void onServiceOwnerChanged(const QString& name, const QString& oldOwner,
		const QString& newOwner);

private:
	QVariantMap transparency_;
	bool queryDaemon();
	void queryColors();
	void queryWallpaper();
	void setAvailable(bool available);

	QDBusInterface* iface_{nullptr};
	QString barPosition_{QStringLiteral("top")};
	QString barMonitors_{QStringLiteral("primary")};
	QString colorScheme_{QStringLiteral("dark")};
	QString mainColor_{QStringLiteral("purple")};
	QString wallpaperType_{QStringLiteral("color")};
	QString wallpaperPath_;
	QString wallpaperColor_{QStringLiteral("#17122b")};
	QString wallpaperFit_{QStringLiteral("cover")};
	bool available_{false};
};

} // namespace pane::settings
