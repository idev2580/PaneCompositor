// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QObject>
#include <QUrl>
#include <QVariantMap>

namespace pane::lockscreen {

class LockStatus final : public QObject {
	Q_OBJECT
	Q_PROPERTY(int battery READ battery NOTIFY batteryChanged)
	Q_PROPERTY(QVariantMap wallpaper READ wallpaper NOTIFY wallpaperChanged)

public:
	explicit LockStatus(QObject* parent);
	int battery() const { return battery_; }
	QVariantMap wallpaper() const { return wallpaper_; }

Q_SIGNALS:
	void batteryChanged();
	void wallpaperChanged();

private Q_SLOTS:
	void refreshBattery();
	void refreshWallpaper();

private:
	int battery_{-1};
	QVariantMap wallpaper_;
	unsigned batteryRequest_{};
	unsigned wallpaperRequest_{};
};

} // namespace pane::lockscreen
