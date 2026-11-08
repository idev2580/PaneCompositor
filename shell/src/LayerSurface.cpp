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
        return;
    }
    layer->setLayer(Layer::LayerOverlay);
    layer->setExclusiveZone(0);
    layer->setKeyboardInteractivity(Layer::KeyboardInteractivityOnDemand);
    if (role == Role::Launcher) {
        layer->setScope(QStringLiteral("pane-launcher-panel"));
        layer->setAnchors(Layer::Anchors{Layer::AnchorTop} | Layer::AnchorBottom |
            Layer::AnchorLeft | Layer::AnchorRight);
        layer->setDesiredSize(QSize{0, 0});
        layer->setMargins(QMargins{});
    } else if (role == Role::Tasks) {
        layer->setScope(QStringLiteral("pane-window-list"));
        layer->setAnchors(Layer::Anchors{Layer::AnchorTop});
        layer->setDesiredSize(window.size());
        layer->setMargins(QMargins{0, barHeight, 0, 0});
    } else {
        layer->setScope(QStringLiteral("pane-control-panel"));
        layer->setAnchors(Layer::Anchors{Layer::AnchorTop} | Layer::AnchorBottom | Layer::AnchorRight);
        layer->setDesiredSize(QSize{360, 0});
        layer->setMargins(QMargins{0, barHeight, 0, 0});
    }
}
} // namespace pane::shell
