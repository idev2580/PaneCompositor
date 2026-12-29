// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QPoint>
class QScreen;
class QString;
class QWindow;
namespace pane::shell {
// Configure before showing the window: its Wayland role cannot change later.
// Position (top/bottom edge) can be re-applied live afterwards through
// reposition(); the output cannot, so screens are fixed at configure time.
class LayerSurface final {
public:
    enum class Role { TopBar, Launcher, Controls, Tasks, Background, Toast, ButtonHint };
    enum class Position { Top, Bottom };
    static Position positionFromString(const QString& position);
    static void configure(QWindow& window, Role role, int barHeight,
        Position position = Position::Top, QScreen* screen = nullptr, QPoint hintMargins = {});
    static void reposition(QWindow& window, Role role, int barHeight, Position position);
};
} // namespace pane::shell
