// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QObject>
#include <QPointer>
class QQmlApplicationEngine;
class QQuickWindow;
namespace pane::polkit {
class AuthenticationRequest;
class ColorSchemeClient;
// Owns the QML dialog. The window is a layer-shell surface on the
// overlay layer with exclusive keyboard interactivity, anchored to all
// edges of the output the compositor picks, so it covers the screen and
// keeps the keyboard until it is answered (docs/design/PolkitAgent.md P3).
// It is shown while the request is active. If the compositor closes the
// surface while a request is active, the request is cancelled.
class AuthenticationWindow final : public QObject {
    Q_OBJECT
public:
    AuthenticationWindow(QQmlApplicationEngine& engine, AuthenticationRequest& request,
        ColorSchemeClient& colors, QObject* parent = nullptr);
    // Loads the dialog. Returns false if QML failed to load.
    bool load();
private:
    void configureLayer();
    void sync();
    QQmlApplicationEngine& engine_;
    AuthenticationRequest& request_;
    ColorSchemeClient& colors_;
    QPointer<QQuickWindow> window_;
};
}
