#include "pane/shell/ShellApplication.hpp"
#include "pane/shell/ApplicationModel.hpp"
#include "pane/shell/WindowModel.hpp"
#include "pane/shell/SessionController.hpp"
#include "pane/shell/LayerSurface.hpp"
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QWindow>
#include <cstdlib>

namespace pane::shell {
int ShellApplication::run(int argc, char** argv) {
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
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("applications"), QVariant::fromValue(&applications)},
        {QStringLiteral("windows"), QVariant::fromValue(&windows)},
        {QStringLiteral("session"), QVariant::fromValue(&session)}});
    engine.loadFromModule(QStringLiteral("PaneShell"), QStringLiteral("Main"));
    if (engine.rootObjects().isEmpty()) return EXIT_FAILURE;
    QObject* root = engine.rootObjects().first();
    const int barHeight = root->property("barHeight").toInt();
    const auto windowFor = [root](const char* name) {
        return qobject_cast<QWindow*>(root->property(name).value<QObject*>());
    };
    auto* bar = windowFor("topBar");
    auto* launcher = windowFor("launcher");
    auto* controls = windowFor("controls");
    auto* tasks = windowFor("tasks");
    if (!bar || !launcher || !controls || !tasks) {
        qCritical("Shell UI is missing a required window.");
        return EXIT_FAILURE;
    }
    LayerSurface::configure(*bar, LayerSurface::Role::TopBar, barHeight);
    LayerSurface::configure(*launcher, LayerSurface::Role::Launcher, barHeight);
    LayerSurface::configure(*controls, LayerSurface::Role::Controls, barHeight);
    LayerSurface::configure(*tasks, LayerSurface::Role::Tasks, barHeight);
    bar->show();
    return application.exec();
}
} // namespace pane::shell
