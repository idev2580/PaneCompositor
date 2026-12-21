// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/polkit/AuthenticationWindow.hpp"
#include "pane/polkit/AuthenticationRequest.hpp"
#include "pane/polkit/ColorSchemeClient.hpp"
#include <LayerShellQt/Window>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
namespace pane::polkit {
AuthenticationWindow::AuthenticationWindow(QQmlApplicationEngine& engine,
    AuthenticationRequest& request, ColorSchemeClient& colors, QObject* parent)
    : QObject{parent}, engine_{engine}, request_{request}, colors_{colors} {}
bool AuthenticationWindow::load() {
    engine_.setInitialProperties({{QStringLiteral("request"), QVariant::fromValue(&request_)},
        {QStringLiteral("colors"), QVariant::fromValue(&colors_)}});
    engine_.loadFromModule(QStringLiteral("PanePolkitAgent"), QStringLiteral("AuthenticationDialog"));
    if (engine_.rootObjects().isEmpty()) return false;
    window_ = qobject_cast<QQuickWindow*>(engine_.rootObjects().constFirst());
    if (!window_) return false;
    // Must happen before the platform window exists, i.e. before show().
    configureLayer();
    connect(&request_, &AuthenticationRequest::changed, this, &AuthenticationWindow::sync);
    connect(window_, &QWindow::visibleChanged, this, [this](bool visible) {
        if (!visible && request_.active()) request_.cancel();
    });
    sync();
    return true;
}
void AuthenticationWindow::configureLayer() {
    using Layer = LayerShellQt::Window;
    auto* layer = Layer::get(window_);
    layer->setScope(QStringLiteral("pane-polkit-agent"));
    layer->setLayer(Layer::LayerOverlay);
    layer->setKeyboardInteractivity(Layer::KeyboardInteractivityExclusive);
    layer->setAnchors(Layer::Anchors{Layer::AnchorTop} | Layer::AnchorBottom |
        Layer::AnchorLeft | Layer::AnchorRight);
    layer->setDesiredSize(QSize{0, 0});
    layer->setExclusiveZone(-1);
    // No output given: the compositor picks one (Pane uses the center output).
    layer->setWantsToBeOnActiveScreen(true);
}
void AuthenticationWindow::sync() {
    if (!window_) return;
    if (request_.active() && !window_->isVisible()) {
        window_->show();
        window_->requestActivate();
    } else if (!request_.active() && window_->isVisible()) {
        window_->hide();
    }
}
}
