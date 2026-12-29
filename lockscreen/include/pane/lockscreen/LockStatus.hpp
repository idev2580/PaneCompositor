// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QObject>
#include <QFileSystemWatcher>
#include <QSize>
#include <QUrl>
#include <QVariantMap>

namespace pane::lockscreen {

class LockStatus final : public QObject {
	Q_OBJECT
	Q_PROPERTY(int battery READ battery NOTIFY batteryChanged)
	Q_PROPERTY(QVariantMap wallpaper READ wallpaper NOTIFY wallpaperChanged)
	Q_PROPERTY(QString colorScheme READ colorScheme NOTIFY colorSchemeChanged)
	Q_PROPERTY(QString mainColor READ mainColor NOTIFY mainColorChanged)

public:
	explicit LockStatus(QObject* parent);
	int battery() const { return battery_; }
	QVariantMap wallpaper() const { return wallpaper_; }
	QString colorScheme() const { return colorScheme_; }
	QString mainColor() const { return mainColor_; }

	Q_INVOKABLE QUrl wallpaperSource(const QUrl& source, const QString& fit, QSize size) const;

Q_SIGNALS:
	void batteryChanged();
	void wallpaperChanged();
	void colorSchemeChanged();
	void mainColorChanged();

private Q_SLOTS:
	void refreshBattery();
	void refreshWallpaper();
	void refreshColorScheme();
	void refreshMainColor();

private:
	QFileSystemWatcher wallpaperWatcher_;
	int battery_{-1};
	QVariantMap wallpaper_;
	QVariantMap pendingWallpaper_;
	QString colorScheme_{QStringLiteral("dark")};
	QString mainColor_{QStringLiteral("purple")};
	unsigned batteryRequest_{};
	unsigned wallpaperRequest_{};
	unsigned colorSchemeRequest_{};
	unsigned mainColorRequest_{};
};

} // namespace pane::lockscreen
