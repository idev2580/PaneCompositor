// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "PowerProfiles.hpp"
#include "pane/shell/ShellApplication.hpp"
#include "pane/shell/ApplicationModel.hpp"
#include "pane/shell/BarScreens.hpp"
#include "pane/shell/DesktopScreens.hpp"
#include "pane/shell/CompositorEvents.hpp"
#include "pane/shell/WindowModel.hpp"
#include "pane/shell/SessionController.hpp"
#include "pane/shell/ShellSettings.hpp"
#include "pane/shell/LockControl.hpp"
#include "pane/shell/LayerSurface.hpp"
#include "pane/shell/AudioControl.hpp"
#include "pane/shell/BatteryControl.hpp"
#include "pane/shell/BluetoothControl.hpp"
#include "pane/shell/BrightnessControl.hpp"
#include "pane/shell/NetworkControl.hpp"
#include "pane/shell/NotificationServer.hpp"
#include "pane/shell/OskControl.hpp"
#include "pane/shell/PortalStatusControl.hpp"
#include "pane/shell/TrayWatcher.hpp"
#include "pane/shell/RotationControl.hpp"
#include "pane/shell/SettingsLauncher.hpp"
#include <QDBusConnection>
#include <QGuiApplication>
#include <QMetaObject>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QTimer>
#include <QWindow>
#include <cstdlib>

namespace pane::shell {
int ShellApplication::run(int argc, char** argv) {
    // Loud failures are useless if Qt routes them away from stderr.
    qputenv("QT_FORCE_STDERR_LOGGING", "1");
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) qputenv("QT_QPA_PLATFORM", "wayland");
    QGuiApplication application{argc, argv};
    QGuiApplication::setApplicationName(QStringLiteral("pane-shell"));
    QGuiApplication::setOrganizationDomain(QStringLiteral("pane.org"));
    QGuiApplication::setQuitOnLastWindowClosed(false);
    if (QGuiApplication::platformName() != QStringLiteral("wayland")) {
        qCritical("Pane Shell requires the Qt Wayland platform plugin.");
        return EXIT_FAILURE;
    }
    QQuickStyle::setStyle(QStringLiteral("Basic"));
    ApplicationModel applications;
    WindowModel windows;
    SessionController session;
    ShellSettings shellSettings;
    BarScreens barScreens{&shellSettings};
    DesktopScreens desktopScreens;
    CompositorEvents compositorEvents;
    NetworkControl network;
    BluetoothControl bluetooth;
    OskControl osk;
    LockControl autoLock;
    RotationControl rotation;
    BrightnessControl brightness;
    AudioControl audio;
    BatteryControl battery;
    // Owns org.freedesktop.Notifications; when another server already
    // owns it the count stays 0 (docs/design/Notifications.md).
    NotificationServer notifications;
    notifications.start(QDBusConnection::sessionBus());
    SettingsLauncher settingsApp;
    PortalStatusControl portalStatus;
    TrayWatcher tray;
    pane::PowerProfiles powerProfiles;
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("powerProfiles"), QVariant::fromValue(&powerProfiles)},
        {QStringLiteral("applications"), QVariant::fromValue(&applications)},
        {QStringLiteral("windows"), QVariant::fromValue(&windows)},
        {QStringLiteral("session"), QVariant::fromValue(&session)},
        {QStringLiteral("shellSettings"), QVariant::fromValue(&shellSettings)},
        {QStringLiteral("barScreens"), QVariant::fromValue(&barScreens)},
        {QStringLiteral("desktopScreens"), QVariant::fromValue(&desktopScreens)},
        {QStringLiteral("network"), QVariant::fromValue(&network)},
        {QStringLiteral("bluetooth"), QVariant::fromValue(&bluetooth)},
        {QStringLiteral("osk"), QVariant::fromValue(&osk)},
        {QStringLiteral("autoLock"), QVariant::fromValue(&autoLock)},
        {QStringLiteral("rotation"), QVariant::fromValue(&rotation)},
        {QStringLiteral("brightness"), QVariant::fromValue(&brightness)},
        {QStringLiteral("audio"), QVariant::fromValue(&audio)},
        {QStringLiteral("battery"), QVariant::fromValue(&battery)},
        {QStringLiteral("notifications"), QVariant::fromValue(&notifications)},
        {QStringLiteral("settingsApp"), QVariant::fromValue(&settingsApp)},
        {QStringLiteral("tray"), QVariant::fromValue(&tray)},
        {QStringLiteral("portalStatus"), QVariant::fromValue(&portalStatus)}});
    engine.loadFromModule(QStringLiteral("PaneShell"), QStringLiteral("Main"));
    if (engine.rootObjects().isEmpty()) return EXIT_FAILURE;
    QObject* root = engine.rootObjects().first();
    const int barHeight = root->property("barHeight").toInt();
    const auto windowFor = [root](const char* name) {
        return qobject_cast<QWindow*>(root->property(name).value<QObject*>());
    };
    // Top bars are QML-instantiated per target screen (see Main.qml) and
    // configure themselves through BarScreens; only the panels are owned
    // and configured here.
    auto* launcher = windowFor("launcher");
    auto* controls = windowFor("controls");
    auto* tasks = windowFor("tasks");
    auto* portalPanel = windowFor("portalPanel");
    auto* barPopup = windowFor("barPopup");
    auto* toast = windowFor("toast");
    if (!barPopup || !toast || !launcher || !controls || !tasks || !portalPanel) {
        qCritical("Shell UI is missing a required window.");
        return EXIT_FAILURE;
    }
    // QML Timer shares the animation clock, so it cannot rescue a stalled reveal.
    auto* revealTimeout = new QTimer(launcher);
    revealTimeout->setSingleShot(true);
    launcher->setProperty("revealTimeout", QVariant::fromValue(revealTimeout));
    auto* controlRevealTimeout = new QTimer(controls);
    controlRevealTimeout->setSingleShot(true);
    controls->setProperty("revealTimeout", QVariant::fromValue(controlRevealTimeout));
    const auto position = [&shellSettings] {
        return LayerSurface::positionFromString(shellSettings.barPosition());
    };
    LayerSurface::configure(*toast, LayerSurface::Role::Toast, 0);
    LayerSurface::configure(*launcher, LayerSurface::Role::Launcher, barHeight, position());
    LayerSurface::configure(*controls, LayerSurface::Role::Controls, barHeight, position());
    LayerSurface::configure(*barPopup, LayerSurface::Role::Controls, barHeight, position());
    LayerSurface::configure(*tasks, LayerSurface::Role::Tasks, barHeight, position());
    LayerSurface::configure(*portalPanel, LayerSurface::Role::Tasks, barHeight, position());
    QObject::connect(&shellSettings, &ShellSettings::barPositionChanged, [&] {
        const auto next = position();
        LayerSurface::reposition(*launcher, LayerSurface::Role::Launcher, barHeight, next);
        LayerSurface::reposition(*controls, LayerSurface::Role::Controls, barHeight, next);
        LayerSurface::reposition(*barPopup, LayerSurface::Role::Controls, barHeight, next);
        LayerSurface::reposition(*tasks, LayerSurface::Role::Tasks, barHeight, next);
        LayerSurface::reposition(*portalPanel, LayerSurface::Role::Tasks, barHeight, next);
    });
    // A password or pairing question already waiting when the shell starts
    // opens the panel only now: a panel shown before configure() would not
    // become a layer surface (docs/design/ControlPanel.md D46).
    QMetaObject::invokeMethod(root, "showPendingRequest");
    QObject::connect(&compositorEvents, &CompositorEvents::toggleLauncherRequested,
        root, [root] { QMetaObject::invokeMethod(root, "toggleLauncher"); });
    return application.exec();
}
} // namespace pane::shell
