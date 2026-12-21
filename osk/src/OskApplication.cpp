// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/osk/OskApplication.hpp"

#include "pane/osk/OskController.hpp"
#include "pane/osk/VirtualKeyboardClient.hpp"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QWindow>

#include <cstdlib>

namespace pane::osk {

int OskApplication::run(int argc, char** argv) {
    qputenv("QT_FORCE_STDERR_LOGGING", "1");
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
        qputenv("QT_QPA_PLATFORM", "wayland");
    }
    QGuiApplication application{argc, argv};
    QGuiApplication::setApplicationName(QStringLiteral("pane-osk"));
    QGuiApplication::setOrganizationDomain(QStringLiteral("pane.org"));
    QGuiApplication::setQuitOnLastWindowClosed(false);
    if (QGuiApplication::platformName() != QStringLiteral("wayland")) {
        qCritical("Pane OSK requires the Qt Wayland platform plugin.");
        return EXIT_FAILURE;
    }
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    VirtualKeyboardClient keyboard;
    OskController controller;

    QQmlApplicationEngine engine;
    engine.setInitialProperties({
        {QStringLiteral("keyboard"), QVariant::fromValue(&keyboard)},
        {QStringLiteral("controller"), QVariant::fromValue(&controller)},
    });
    engine.loadFromModule(QStringLiteral("PaneOsk"), QStringLiteral("OskWindow"));
    if (engine.rootObjects().isEmpty()) {
        return EXIT_FAILURE;
    }
    auto* window = qobject_cast<QWindow*>(engine.rootObjects().first());
    if (!window) {
        qCritical("Pane OSK root object is not a Window.");
        return EXIT_FAILURE;
    }
    controller.attachWindow(window, window->height());
    return application.exec();
}

} // namespace pane::osk
