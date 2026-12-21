// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/CompositorWindows.hpp"
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
namespace pane::shell {
CompositorWindows::CompositorWindows(QObject* parent) : QObject{parent} {
    iface_ = new QDBusInterface{QStringLiteral("org.pane.Compositor"),
        QStringLiteral("/org/pane/Compositor/Windows"),
        QStringLiteral("org.pane.Compositor.Windows"),
        QDBusConnection::sessionBus(), this};
}
bool CompositorWindows::centerWindow(const QString& appId, const QString& title) {
    const QDBusReply<bool> reply = iface_->call(QStringLiteral("CenterWindow"), appId, title);
    return reply.isValid() && reply.value();
}
}
