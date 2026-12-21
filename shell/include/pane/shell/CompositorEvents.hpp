// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QObject>
class QDBusInterface;
namespace pane::shell {
// Subscriber for the compositor window-chrome signal
// (org.pane.Compositor.Shell ToggleLauncher on the session bus).
// Re-emits it as toggleLauncherRequested so ShellApplication can invoke
// the QML launcher. Without a compositor the signal never arrives; the
// client stays inert and harmless.
class CompositorEvents final : public QObject {
    Q_OBJECT
public:
    explicit CompositorEvents(QObject* parent = nullptr);
Q_SIGNALS:
    void toggleLauncherRequested();
private Q_SLOTS:
    void onToggleLauncher();
};
}
