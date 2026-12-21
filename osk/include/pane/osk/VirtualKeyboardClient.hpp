// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "virtual-keyboard-client.h"

#include <QWaylandClientExtension>

#include <cstdint>

struct xkb_context;
struct xkb_keymap;
struct xkb_state;

namespace pane::osk {

// Standard Wayland zwp_virtual_keyboard_v1 client bound on Qt's Wayland
// display. Uploads an XKB keymap once and emits evdev key and modifier events
// into the compositor, where they are routed through Fcitx 5 (or directly to
// the focused client when no input method grabs the keyboard).
class VirtualKeyboardClient final : public QWaylandClientExtension {
    Q_OBJECT
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)

public:
    explicit VirtualKeyboardClient(QObject* parent = nullptr);
    ~VirtualKeyboardClient() override;

    [[nodiscard]] bool ready() const noexcept { return keyboard_ != nullptr; }

    Q_INVOKABLE void keyDown(int evdevCode);
    Q_INVOKABLE void keyUp(int evdevCode);
    Q_INVOKABLE void sendKey(int evdevCode, bool shift, bool ctrl, bool alt,
        bool meta);

Q_SIGNALS:
    void readyChanged();

private:
    const wl_interface* extensionInterface() const override;
    void bind(wl_registry* registry, int id, int version) override;

    bool ensureKeyboard();
    bool uploadKeymap();
    void emitKeyEvent(std::uint32_t evdevCode, bool pressed);
    [[nodiscard]] static std::uint32_t timestampMs() noexcept;

    zwp_virtual_keyboard_manager_v1* manager_{nullptr};
    zwp_virtual_keyboard_v1* keyboard_{nullptr};
    xkb_context* xkbContext_{nullptr};
    xkb_keymap* xkbKeymap_{nullptr};
    xkb_state* xkbState_{nullptr};
};

} // namespace pane::osk
