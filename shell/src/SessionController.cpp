// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/SessionController.hpp"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDir>
#include <QFileInfo>
#include <QUrl>
#include <pwd.h>
#include <unistd.h>
namespace pane::shell {
QString SessionController::userName() const {
    if (const auto* user = getpwuid(getuid())) return QString::fromLocal8Bit(user->pw_name);
    return qEnvironmentVariable("USER");
}
QString SessionController::userIcon() const {
    const QString path = QDir::home().filePath(".face");
    return QFileInfo::exists(path) ? QUrl::fromLocalFile(path).toString() : QString{};
}
void SessionController::finish(const QString& error) {
    busy_ = false; error_ = error; Q_EMIT changed();
}
void SessionController::request(const QString& action) {
    if (busy_ || (action != "logout" && action != "suspend" && action != "reboot" && action != "poweroff")) return;
    busy_ = true; error_.clear(); Q_EMIT changed();
    const bool logout = action == "logout";
    const QString method = logout ? QStringLiteral("Logout")
        : action == "suspend" ? QStringLiteral("Suspend")
        : action == "reboot" ? QStringLiteral("Reboot")
        : QStringLiteral("PowerOff");
    auto message = logout
        ? QDBusMessage::createMethodCall("org.pane.Compositor",
            "/org/pane/Compositor/Session", "org.pane.Compositor.Session", method)
        : QDBusMessage::createMethodCall("org.freedesktop.login1",
            "/org/freedesktop/login1", "org.freedesktop.login1.Manager", method);
    if (!logout) message << true; // Allow the system's normal policy authentication UI.
    const auto bus = logout ? QDBusConnection::sessionBus() : QDBusConnection::systemBus();
    auto* pending = new QDBusPendingCallWatcher(bus.asyncCall(message), this);
    connect(pending, &QDBusPendingCallWatcher::finished, this, [this](auto* watcher) {
        const QDBusMessage reply = watcher->reply();
        watcher->deleteLater();
        if (reply.type() == QDBusMessage::ErrorMessage) { finish(reply.errorMessage()); return; }
        finish({});
    });
}
}
