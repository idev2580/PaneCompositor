// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/CompositorEvents.hpp"
#include <QDBusConnection>
namespace pane::shell {
CompositorEvents::CompositorEvents(QObject* parent) : QObject{parent} {
    QDBusConnection::sessionBus().connect(QStringLiteral("org.pane.Compositor"),
        QStringLiteral("/org/pane/Compositor/Shell"),
        QStringLiteral("org.pane.Compositor.Shell"),
        QStringLiteral("ToggleLauncher"), this, SLOT(onToggleLauncher()));
}
void CompositorEvents::onToggleLauncher() {
    Q_EMIT toggleLauncherRequested();
}
}
