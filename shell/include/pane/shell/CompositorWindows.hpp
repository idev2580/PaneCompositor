// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QObject>
class QDBusInterface;
namespace pane::shell {
// Thin client for the compositor window-control API
// (org.pane.Compositor.Windows). Returns false when the compositor is
// unreachable or no window matched; never throws, never blocks the UI
// beyond a normal local D-Bus round trip.
class CompositorWindows final : public QObject {
    Q_OBJECT
public:
    explicit CompositorWindows(QObject* parent = nullptr);
    bool centerWindow(const QString& appId, const QString& title);
private:
    QDBusInterface* iface_{nullptr};
};
}
