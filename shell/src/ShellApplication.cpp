#include "pane/shell/ShellApplication.hpp"
#include "pane/shell/ApplicationModel.hpp"
#include "pane/shell/BarScreens.hpp"
#include "pane/shell/CompositorEvents.hpp"
#include "pane/shell/WindowModel.hpp"
#include "pane/shell/SessionController.hpp"
#include "pane/shell/ShellSettings.hpp"
#include "pane/shell/LayerSurface.hpp"
#include "pane/shell/AudioControl.hpp"
#include "pane/shell/BatteryControl.hpp"
#include "pane/shell/BluetoothControl.hpp"
#include "pane/shell/BrightnessControl.hpp"
#include "pane/shell/NetworkControl.hpp"
#include "pane/shell/NotificationServer.hpp"
#include "pane/shell/RotationControl.hpp"
#include <QDBusConnection>
#include <QGuiApplication>
#include <QMetaObject>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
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
    CompositorEvents compositorEvents;
    NetworkControl network;
    BluetoothControl bluetooth;
    RotationControl rotation;
    BrightnessControl brightness;
    AudioControl audio;
    BatteryControl battery;
    // Owns org.freedesktop.Notifications; when another server already
    // owns it the count stays 0 (docs/design/Notifications.md).
    NotificationServer notifications;
    notifications.start(QDBusConnection::sessionBus());
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("applications"), QVariant::fromValue(&applications)},
        {QStringLiteral("windows"), QVariant::fromValue(&windows)},
        {QStringLiteral("session"), QVariant::fromValue(&session)},
        {QStringLiteral("shellSettings"), QVariant::fromValue(&shellSettings)},
        {QStringLiteral("barScreens"), QVariant::fromValue(&barScreens)},
        {QStringLiteral("network"), QVariant::fromValue(&network)},
        {QStringLiteral("bluetooth"), QVariant::fromValue(&bluetooth)},
        {QStringLiteral("rotation"), QVariant::fromValue(&rotation)},
        {QStringLiteral("brightness"), QVariant::fromValue(&brightness)},
        {QStringLiteral("audio"), QVariant::fromValue(&audio)},
        {QStringLiteral("battery"), QVariant::fromValue(&battery)},
        {QStringLiteral("notifications"), QVariant::fromValue(&notifications)}});
    engine.loadFromModule(QStringLiteral("PaneShell"), QStringLiteral("Main"));
    if (engine.rootObjects().isEmpty()) return EXIT_FAILURE;
    // Draft check of the colour schemes (requirement 23): PANE_SHELL_THEME
    // is dark-purple, dark-blue, light-purple or light-blue.
    const QString themeName = qEnvironmentVariable("PANE_SHELL_THEME");
    if (!themeName.isEmpty()) {
        if (auto* theme = engine.singletonInstance<QObject*>(QStringLiteral("PaneShell"), QStringLiteral("Theme"))) {
            theme->setProperty("dark", !themeName.startsWith(QStringLiteral("light")));
            theme->setProperty("mainColor", themeName.endsWith(QStringLiteral("blue")) ? QStringLiteral("blue") : QStringLiteral("purple"));
        }
    }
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
    if (!launcher || !controls || !tasks) {
        qCritical("Shell UI is missing a required window.");
        return EXIT_FAILURE;
    }
    const auto position = [&shellSettings] {
        return LayerSurface::positionFromString(shellSettings.barPosition());
    };
    LayerSurface::configure(*launcher, LayerSurface::Role::Launcher, barHeight, position());
    LayerSurface::configure(*controls, LayerSurface::Role::Controls, barHeight, position());
    LayerSurface::configure(*tasks, LayerSurface::Role::Tasks, barHeight, position());
    QObject::connect(&shellSettings, &ShellSettings::barPositionChanged, [&] {
        const auto next = position();
        LayerSurface::reposition(*controls, LayerSurface::Role::Controls, barHeight, next);
        LayerSurface::reposition(*tasks, LayerSurface::Role::Tasks, barHeight, next);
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
