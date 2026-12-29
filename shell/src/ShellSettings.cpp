// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/ShellSettings.hpp"
#include "LockWallpaperPreparer.hpp"
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QTimer>
namespace pane::shell {
namespace {
constexpr const char* serviceName = "org.pane.Settings";
constexpr const char* objectPath = "/org/pane/Settings/Shell";
constexpr const char* interfaceName = "org.pane.Settings.Shell";
bool isValidPosition(const QString& position) {
    return position == QStringLiteral("top") || position == QStringLiteral("bottom");
}
bool isValidMonitors(const QString& monitors) {
    return monitors == QStringLiteral("all") || monitors == QStringLiteral("primary");
}
bool isValidColorScheme(const QString& scheme) {
    return scheme == QStringLiteral("dark") || scheme == QStringLiteral("light");
}
bool isValidMainColor(const QString& color) {
    return color == QStringLiteral("purple") || color == QStringLiteral("blue");
}
bool isValidWallpaperType(const QString& type) {
    return type == QStringLiteral("color") || type == QStringLiteral("image");
}
bool isValidWallpaperColor(const QString& color) {
    if (color.size() != 7 || color[0] != QLatin1Char('#')) return false;
    for (qsizetype i = 1; i < color.size(); ++i) {
        const ushort code = color[i].unicode();
        const bool hex = (code >= '0' && code <= '9') || (code >= 'a' && code <= 'f') ||
            (code >= 'A' && code <= 'F');
        if (!hex) return false;
    }
    return true;
}
bool isValidWallpaperFit(const QString& fit) {
    return fit == QStringLiteral("cover") || fit == QStringLiteral("contain") ||
        fit == QStringLiteral("stretch") || fit == QStringLiteral("center") ||
        fit == QStringLiteral("tile");
}
}
ShellSettings::ShellSettings(QObject* parent) : QObject{parent} {
    new LockWallpaperPreparer(this);
    iface_ = new QDBusInterface{QString::fromLatin1(serviceName),
        QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
        QDBusConnection::sessionBus(), this};
    QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
        QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
        QStringLiteral("PanelTransparencyChanged"), this, SLOT(onDaemonChanged()));
    QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
        QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
        QStringLiteral("BarPositionChanged"), this, SLOT(onDaemonChanged()));
    QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
        QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
        QStringLiteral("BarMonitorsChanged"), this, SLOT(onDaemonChanged()));
    QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
        QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
        QStringLiteral("ColorSchemeChanged"), this, SLOT(onDaemonChanged()));
    QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
        QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
        QStringLiteral("MainColorChanged"), this, SLOT(onDaemonChanged()));
    QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
        QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
        QStringLiteral("WallpaperChanged"), this, SLOT(onDaemonChanged()));
    connect(QDBusConnection::sessionBus().interface(),
        &QDBusConnectionInterface::serviceOwnerChanged, this,
        &ShellSettings::onServiceOwnerChanged);
    refresh();
    // The daemon normally answers within milliseconds; still missing after
    // this grace period means the settings plane is down, which must be
    // loud because the shell cannot show bars without it.
    QTimer::singleShot(10000, this, [this] {
        if (!available_)
            qCritical("Settings daemon (org.pane.Settings.Shell) unreachable; shell bars disabled until it answers");
    });
}
QUrl ShellSettings::wallpaperSource() const {
    return wallpaperPath_.isEmpty() ? QUrl{} : QUrl::fromLocalFile(wallpaperPath_);
}
void ShellSettings::refresh() {
    const bool answered = queryDaemon();
    if (answered) {
        queryColorScheme();
        queryWallpaper();
        const QDBusReply<QVariantMap> panels = iface_->call(QStringLiteral("GetPanelTransparency"));
        if (panels.isValid() && transparency_ != panels.value()) {
            transparency_ = panels.value();
            Q_EMIT transparencyChanged();
        }
    }
    setAvailable(answered);
}
// Kept apart from the bar values: colours the daemon cannot give leave
// the previous colours, they do not take the bars away.
void ShellSettings::queryColorScheme() {
    const QDBusReply<QString> scheme = iface_->call(QStringLiteral("GetColorScheme"));
    if (!scheme.isValid() || !isValidColorScheme(scheme.value())) {
        qWarning("Settings daemon gave no valid colour scheme; keeping previous");
    } else if (colorScheme_ != scheme.value()) {
        colorScheme_ = scheme.value();
        Q_EMIT colorSchemeChanged();
    }
    const QDBusReply<QString> color = iface_->call(QStringLiteral("GetMainColor"));
    if (!color.isValid() || !isValidMainColor(color.value())) {
        qWarning("Settings daemon gave no valid main colour; keeping previous");
    } else if (mainColor_ != color.value()) {
        mainColor_ = color.value();
        Q_EMIT mainColorChanged();
    }
}
void ShellSettings::queryWallpaper() {
    bool changed = false;
    const QDBusReply<QString> type = iface_->call(QStringLiteral("GetWallpaperType"));
    if (type.isValid() && isValidWallpaperType(type.value()) && wallpaperType_ != type.value()) {
        wallpaperType_ = type.value();
        changed = true;
    }
    const QDBusReply<QString> path = iface_->call(QStringLiteral("GetWallpaperPath"));
    if (path.isValid() && wallpaperPath_ != path.value()) {
        wallpaperPath_ = path.value();
        changed = true;
    }
    const QDBusReply<QString> color = iface_->call(QStringLiteral("GetWallpaperColor"));
    if (color.isValid() && isValidWallpaperColor(color.value())) {
        const QString normalized = color.value().toLower();
        if (wallpaperColor_ != normalized) {
            wallpaperColor_ = normalized;
            changed = true;
        }
    }
    const QDBusReply<QString> fit = iface_->call(QStringLiteral("GetWallpaperFit"));
    if (fit.isValid() && isValidWallpaperFit(fit.value()) && wallpaperFit_ != fit.value()) {
        wallpaperFit_ = fit.value();
        changed = true;
    }
    if (changed) Q_EMIT wallpaperChanged();
}
void ShellSettings::onDaemonChanged() {
    refresh();
}
void ShellSettings::onServiceOwnerChanged(const QString& name, const QString&, const QString&) {
    if (name == QString::fromLatin1(serviceName)) refresh();
}
bool ShellSettings::queryDaemon() {
    const QDBusReply<QString> position = iface_->call(QStringLiteral("GetBarPosition"));
    const QDBusReply<QString> monitors = iface_->call(QStringLiteral("GetBarMonitors"));
    if (!position.isValid() || !monitors.isValid()) return false;
    if (!isValidPosition(position.value()) || !isValidMonitors(monitors.value())) {
        qWarning("Settings daemon returned invalid shell values; keeping previous");
        return true;
    }
    if (barPosition_ != position.value()) {
        barPosition_ = position.value();
        Q_EMIT barPositionChanged();
    }
    if (barMonitors_ != monitors.value()) {
        barMonitors_ = monitors.value();
        Q_EMIT barMonitorsChanged();
    }
    return true;
}
void ShellSettings::setAvailable(bool available) {
    if (available_ == available) return;
    available_ = available;
    Q_EMIT availableChanged();
}
}
