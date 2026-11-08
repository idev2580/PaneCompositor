#pragma once
class QWindow;
namespace pane::shell {
// Configure before showing the window: its Wayland role cannot change later.
class LayerSurface final {
public:
    enum class Role { TopBar, Launcher, Controls };
    static void configure(QWindow& window, Role role, int barHeight);
};
} // namespace pane::shell
