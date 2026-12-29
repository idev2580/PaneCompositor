// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/LayerSurface.hpp"
#include <LayerShellQt/Window>
#include <QScreen>
#include <QWindow>

namespace pane::shell {
namespace {
LayerShellQt::Window::Anchors barAnchors(LayerSurface::Position position) {
    using Layer = LayerShellQt::Window;
    const Layer::Anchor edge = position == LayerSurface::Position::Top
        ? Layer::AnchorTop
        : Layer::AnchorBottom;
    return Layer::Anchors{edge} | Layer::AnchorLeft | Layer::AnchorRight;
}
QMargins edgeMargins(LayerSurface::Position position, int barHeight) {
    return position == LayerSurface::Position::Top ? QMargins{0, barHeight, 0, 0} : QMargins{0, 0, 0, barHeight};
}
}

LayerSurface::Position LayerSurface::positionFromString(const QString& position) {
    return position == QStringLiteral("bottom") ? Position::Bottom : Position::Top;
}

void LayerSurface::configure(QWindow& window, Role role, int barHeight, Position position, QScreen* screen, QPoint hintMargins) {
    using Layer = LayerShellQt::Window;
    auto* layer = Layer::get(&window);
    if (role == Role::Background) {
        layer->setScope(QStringLiteral("pane-desktop-background"));
        layer->setLayer(Layer::LayerBackground);
        layer->setAnchors(Layer::Anchors{Layer::AnchorTop} | Layer::AnchorBottom |
            Layer::AnchorLeft | Layer::AnchorRight);
        layer->setDesiredSize(QSize{0, 0});
        layer->setExclusiveZone(-1);
        layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
        if (screen) {
            window.setScreen(screen);
            layer->setScreen(screen);
        }
        layer->setCloseOnDismissed(true);
        return;
    }
    if (role == Role::TopBar) {
        layer->setScope(QStringLiteral("pane-top-bar"));
        layer->setLayer(Layer::LayerTop);
        layer->setAnchors(barAnchors(position));
        layer->setDesiredSize(QSize{0, barHeight});
        layer->setExclusiveZone(barHeight);
        layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
        if (screen) {
            window.setScreen(screen);
            layer->setScreen(screen);
        }
        layer->setCloseOnDismissed(true);
        return;
    }
    layer->setLayer(Layer::LayerOverlay);
    if (role == Role::ButtonHint) {
        layer->setScope(QStringLiteral("pane-button-hint"));
        layer->setScreen(screen);
        layer->setExclusiveZone(-1);
        layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
        const auto edge = position == Position::Top ? Layer::AnchorTop : Layer::AnchorBottom;
        layer->setAnchors(Layer::Anchors{edge} | Layer::AnchorLeft);
        auto margins = edgeMargins(position, hintMargins.y());
        margins.setLeft(hintMargins.x());
        layer->setMargins(margins);
        layer->setDesiredSize(window.size());
        return;
    }
    if (role == Role::Toast) {
        layer->setScope(QStringLiteral("pane-level-toast"));
        layer->setExclusiveZone(-1);
        layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
        layer->setAnchors(Layer::Anchors{});
        layer->setDesiredSize(window.size());
        return;
    }
    layer->setExclusiveZone(0);
    layer->setKeyboardInteractivity(Layer::KeyboardInteractivityOnDemand);
    layer->setMargins(edgeMargins(position, barHeight));
    if (role == Role::Tasks) {
        layer->setScope(QStringLiteral("pane-window-list"));
        const auto edge = position == Position::Top
            ? Layer::AnchorTop
            : Layer::AnchorBottom;
        layer->setAnchors(Layer::Anchors{edge});
        layer->setDesiredSize(window.size());
    } else {
        // Both overlays span the output except for the interactive bar.
        layer->setScope(role == Role::Launcher ? QStringLiteral("pane-launcher-panel")
                                               : QStringLiteral("pane-control-panel"));
        layer->setAnchors(Layer::Anchors{Layer::AnchorTop} | Layer::AnchorBottom |
            Layer::AnchorLeft | Layer::AnchorRight);
        layer->setDesiredSize(QSize{0, 0});
    }
}

void LayerSurface::reposition(QWindow& window, Role role, int barHeight, Position position) {
    using Layer = LayerShellQt::Window;
    auto* layer = Layer::get(&window);
    if (role == Role::Background) return;
    if (role == Role::TopBar) {
        layer->setAnchors(barAnchors(position));
        layer->setExclusiveZone(barHeight);
    } else if (role == Role::Tasks) {
        const auto edge = position == Position::Top
            ? Layer::AnchorTop
            : Layer::AnchorBottom;
        layer->setAnchors(Layer::Anchors{edge});
        layer->setMargins(edgeMargins(position, barHeight));
    } else {
        layer->setMargins(edgeMargins(position, barHeight));
    }
    // Layer state applies on the next surface commit; force a frame so a
    // hidden-then-shown panel and an idle bar both pick it up promptly.
    window.requestUpdate();
}
} // namespace pane::shell
