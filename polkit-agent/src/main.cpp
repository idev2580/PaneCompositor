// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/polkit/AuthenticationListener.hpp"
#include "pane/polkit/AuthenticationRequest.hpp"
#include "pane/polkit/AuthenticationWindow.hpp"
#include "pane/polkit/ColorSchemeClient.hpp"
#include <PolkitQt1/Subject>
#include <QDebug>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <cstdlib>
#include <unistd.h>
namespace {
constexpr const char* agentObjectPath = "/org/pane/PolicyKit1/AuthenticationAgent";
}
int main(int argc, char** argv) {
    qputenv("QT_FORCE_STDERR_LOGGING", "1");
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) qputenv("QT_QPA_PLATFORM", "wayland");
    QGuiApplication application{argc, argv};
    QGuiApplication::setApplicationName(QStringLiteral("pane-polkit-agent"));
    QGuiApplication::setQuitOnLastWindowClosed(false);
    QQuickStyle::setStyle(QStringLiteral("Basic"));
    pane::polkit::AuthenticationRequest request;
    pane::polkit::ColorSchemeClient colors;
    QQmlApplicationEngine engine;
    pane::polkit::AuthenticationWindow window{engine, request, colors};
    if (!window.load()) {
        qCritical("Failed to load the authentication dialog");
        return EXIT_FAILURE;
    }
    pane::polkit::AuthenticationListener listener{request};
    // The agent serves the login session this process belongs to, as
    // polkit-kde-agent-1 and lxqt-policykit do.
    const PolkitQt1::UnixSessionSubject session{::getpid()};
    if (!listener.registerListener(session, QString::fromLatin1(agentObjectPath))) {
        qCritical("Could not register as the polkit authentication agent "
                  "(is another agent running for this session?)");
        return EXIT_FAILURE;
    }
    qInfo("Registered as the polkit authentication agent");
    // Only now ask the settings daemon for the colour scheme: registration
    // must not wait on it. Until the replies arrive the dialog is dark and
    // purple.
    colors.refresh();
    return application.exec();
}
