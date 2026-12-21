// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/SessionController.hpp"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusObjectPath>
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
    const QString method = action == "logout" ? QStringLiteral("GetSessionByPID")
        : action == "suspend" ? QStringLiteral("Suspend")
        : action == "reboot" ? QStringLiteral("Reboot")
        : QStringLiteral("PowerOff");
    auto message = QDBusMessage::createMethodCall("org.freedesktop.login1",
        "/org/freedesktop/login1", "org.freedesktop.login1.Manager", method);
    if (action == "logout") message << static_cast<uint>(getpid());
    else message << true; // Allow the system's normal policy authentication UI.
    auto* pending = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(message), this);
    connect(pending, &QDBusPendingCallWatcher::finished, this, [this, action](auto* watcher) {
        const QDBusMessage reply = watcher->reply();
        watcher->deleteLater();
        if (reply.type() == QDBusMessage::ErrorMessage) { finish(reply.errorMessage()); return; }
        if (action != "logout") { finish({}); return; }
        const QDBusPendingReply<QDBusObjectPath> pathReply = *watcher;
        if (pathReply.isError()) { finish(pathReply.error().message()); return; }
        auto terminate = QDBusMessage::createMethodCall("org.freedesktop.login1",
            pathReply.value().path(), "org.freedesktop.login1.Session", "Terminate");
        auto* ending = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(terminate), this);
        connect(ending, &QDBusPendingCallWatcher::finished, this, [this](auto* call) {
            finish(call->isError() ? call->error().message() : QString{});
            call->deleteLater();
        });
    });
}
}
