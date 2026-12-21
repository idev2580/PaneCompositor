// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/polkit/ColorSchemeClient.hpp"
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
namespace pane::polkit {
namespace {
constexpr const char* serviceName = "org.pane.Settings";
constexpr const char* objectPath = "/org/pane/Settings/Shell";
constexpr const char* interfaceName = "org.pane.Settings.Shell";
}
ColorSchemeClient::ColorSchemeClient(QObject* parent) : QObject{parent} {
    for (const char* signal : {"ColorSchemeChanged", "MainColorChanged"}) {
        QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
            QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
            QString::fromLatin1(signal), this, SLOT(onDaemonChanged()));
    }
    if (auto* bus = QDBusConnection::sessionBus().interface()) {
        connect(bus, &QDBusConnectionInterface::serviceOwnerChanged, this,
            &ColorSchemeClient::onServiceOwnerChanged);
    }
}
void ColorSchemeClient::refresh() {
    read(QStringLiteral("GetColorScheme"));
    read(QStringLiteral("GetMainColor"));
}
void ColorSchemeClient::read(const QString& method) {
    // A plain asynchronous call: no QDBusInterface, whose construction
    // introspects the daemon and blocks.
    const QDBusMessage message = QDBusMessage::createMethodCall(QString::fromLatin1(serviceName),
        QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName), method);
    auto* watcher = new QDBusPendingCallWatcher{QDBusConnection::sessionBus().asyncCall(message), this};
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, method](QDBusPendingCallWatcher* call) {
        call->deleteLater();
        const QDBusPendingReply<QString> reply = *call;
        if (reply.isError()) return; // no daemon: keep what we have
        const QString value = reply.value();
        if (method == QStringLiteral("GetColorScheme")) {
            if ((value == QStringLiteral("dark") || value == QStringLiteral("light")) && value != colorScheme_) {
                colorScheme_ = value;
                Q_EMIT colorSchemeChanged();
            }
        } else if ((value == QStringLiteral("purple") || value == QStringLiteral("blue")) && value != mainColor_) {
            mainColor_ = value;
            Q_EMIT mainColorChanged();
        }
    });
}
void ColorSchemeClient::onDaemonChanged() {
    refresh();
}
void ColorSchemeClient::onServiceOwnerChanged(const QString& name, const QString&, const QString& newOwner) {
    if (name == QString::fromLatin1(serviceName) && !newOwner.isEmpty()) refresh();
}
}
