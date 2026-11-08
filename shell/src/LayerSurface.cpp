#include "pane/shell/LayerSurface.hpp"
#include <LayerShellQt/Window>
#include <QWindow>

namespace pane::shell {
void LayerSurface::configure(QWindow& window, Role role, int barHeight) {
    using Layer = LayerShellQt::Window;
    auto* layer = Layer::get(&window);
    if (role == Role::TopBar) {
        layer->setScope(QStringLiteral("pane-top-bar"));
        layer->setLayer(Layer::LayerTop);
        layer->setAnchors(Layer::Anchors{Layer::AnchorTop} | Layer::AnchorLeft | Layer::AnchorRight);
        layer->setDesiredSize(QSize{0, barHeight});
        layer->setExclusiveZone(barHeight);
        layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
    } else {
        const bool launcher = role == Role::Launcher;
        layer->setScope(launcher ? QStringLiteral("pane-launcher-panel") : QStringLiteral("pane-control-panel"));
        layer->setLayer(Layer::LayerOverlay);
        layer->setAnchors(Layer::Anchors{Layer::AnchorTop} | Layer::AnchorBottom |
            (launcher ? Layer::AnchorLeft : Layer::AnchorRight));
        layer->setDesiredSize(QSize{360, 0});
        layer->setMargins(QMargins{0, barHeight, 0, 0});
        layer->setExclusiveZone(0);
        layer->setKeyboardInteractivity(Layer::KeyboardInteractivityOnDemand);
    }
}
} // namespace pane::shell
