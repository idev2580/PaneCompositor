// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "../../common/LockWallpaper.hpp"
#include "pane/shell/ShellSettings.hpp"
#include <QFileSystemWatcher>
#include <QGuiApplication>
#include <QScreen>
#include <QThreadPool>
#include <QTimer>

namespace pane::shell {

class LockWallpaperPreparer final : public QObject {
public:
    explicit LockWallpaperPreparer(ShellSettings* settings)
        : QObject(settings), settings_(settings) {
        worker_.setMaxThreadCount(1);
        debounce_.setSingleShot(true);
        debounce_.setInterval(75);
        connect(&debounce_, &QTimer::timeout, this, &LockWallpaperPreparer::refresh);
        connect(settings, &ShellSettings::wallpaperChanged, this, [this] { debounce_.start(); });
        connect(&watcher_, &QFileSystemWatcher::fileChanged, this, [this] { debounce_.start(); });
        connect(qGuiApp, &QGuiApplication::screenAdded, this, &LockWallpaperPreparer::watch);
        connect(qGuiApp, &QGuiApplication::screenRemoved, this, [this] { debounce_.start(); });
        for (auto* screen : QGuiApplication::screens()) watch(screen);
    }

private:
    void watch(QScreen* screen) {
        connect(screen, &QScreen::geometryChanged, this, [this] { debounce_.start(); });
        debounce_.start();
    }

    void refresh() {
        const QString source = settings_->wallpaperType() == "image"
            ? settings_->wallpaperPath() : QString{};
        if (!watcher_.files().isEmpty()) watcher_.removePaths(watcher_.files());
        if (!source.isEmpty()) watcher_.addPath(source);
        QList<QSize> sizes;
        for (auto* screen : QGuiApplication::screens()) {
            if (!sizes.contains(screen->size())) sizes.append(screen->size());
        }
        worker_.clear();
        worker_.start([source, fit = settings_->wallpaperFit(), sizes] {
            const QString dir = lockWallpaper::directory(true);
            if (dir.isEmpty()) return;
            QStringList keep;
            for (const auto size : sizes)
                keep.append(lockWallpaper::prepare(source, fit, size));
            for (const auto& old : QDir(dir).entryList({"*.img"}, QDir::Files)) {
                const QString path = dir + "/" + old;
                if (!keep.contains(path) && lockWallpaper::available(path)) QFile::remove(path);
            }
        });
    }

    ShellSettings* settings_;
    QFileSystemWatcher watcher_;
    QTimer debounce_;
    QThreadPool worker_;
};
}
