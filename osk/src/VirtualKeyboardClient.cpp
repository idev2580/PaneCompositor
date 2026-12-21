// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/osk/VirtualKeyboardClient.hpp"

#include <QGuiApplication>

#include <linux/input-event-codes.h>
#include <sys/mman.h>
#include <unistd.h>
#include <wayland-client.h>
#include <xkbcommon/xkbcommon.h>

#include <chrono>
#include <cstring>

namespace pane::osk {

VirtualKeyboardClient::VirtualKeyboardClient(QObject* parent)
    : QWaylandClientExtension{1} {
    setParent(parent);
    initialize();
}

VirtualKeyboardClient::~VirtualKeyboardClient() {
    if (keyboard_) {
        zwp_virtual_keyboard_v1_destroy(keyboard_);
        keyboard_ = nullptr;
    }
    if (manager_) {
        zwp_virtual_keyboard_manager_v1_destroy(manager_);
        manager_ = nullptr;
    }
    if (xkbState_) {
        xkb_state_unref(xkbState_);
        xkbState_ = nullptr;
    }
    if (xkbKeymap_) {
        xkb_keymap_unref(xkbKeymap_);
        xkbKeymap_ = nullptr;
    }
    if (xkbContext_) {
        xkb_context_unref(xkbContext_);
        xkbContext_ = nullptr;
    }
}

const wl_interface* VirtualKeyboardClient::extensionInterface() const {
    return &zwp_virtual_keyboard_manager_v1_interface;
}

void VirtualKeyboardClient::bind(wl_registry* registry, int id, int version) {
    manager_ = static_cast<zwp_virtual_keyboard_manager_v1*>(
        wl_registry_bind(registry, static_cast<uint32_t>(id),
            extensionInterface(), static_cast<uint32_t>(std::min(version, 1))));
    ensureKeyboard();
}

bool VirtualKeyboardClient::ensureKeyboard() {
    if (keyboard_) {
        return true;
    }
    if (!manager_) {
        return false;
    }
    auto* waylandApp =
        qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    if (!waylandApp) {
        return false;
    }
    wl_seat* seat = waylandApp->seat();
    if (!seat) {
        return false;
    }
    keyboard_ = zwp_virtual_keyboard_manager_v1_create_virtual_keyboard(
        manager_, seat);
    if (!keyboard_) {
        return false;
    }
    if (!uploadKeymap()) {
        zwp_virtual_keyboard_v1_destroy(keyboard_);
        keyboard_ = nullptr;
        return false;
    }
    Q_EMIT readyChanged();
    return true;
}

bool VirtualKeyboardClient::uploadKeymap() {
    if (!xkbContext_) {
        xkbContext_ = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    }
    if (!xkbContext_) {
        return false;
    }
    if (!xkbKeymap_) {
        xkbKeymap_ = xkb_keymap_new_from_names(
            xkbContext_, nullptr, XKB_KEYMAP_COMPILE_NO_FLAGS);
    }
    if (!xkbKeymap_) {
        return false;
    }
    if (!xkbState_) {
        xkbState_ = xkb_state_new(xkbKeymap_);
    }
    if (!xkbState_) {
        return false;
    }

    char* mapStr =
        xkb_keymap_get_as_string(xkbKeymap_, XKB_KEYMAP_FORMAT_TEXT_V1);
    if (!mapStr) {
        return false;
    }
    const std::size_t size = std::strlen(mapStr) + 1;
    const int fd = ::memfd_create("pane-osk-keymap", MFD_CLOEXEC);
    if (fd < 0) {
        std::free(mapStr);
        return false;
    }
    const char* cursor = mapStr;
    std::size_t remaining = size;
    while (remaining > 0) {
        const ssize_t written = ::write(fd, cursor, remaining);
        if (written <= 0) {
            ::close(fd);
            std::free(mapStr);
            return false;
        }
        cursor += written;
        remaining -= static_cast<std::size_t>(written);
    }
    std::free(mapStr);
    ::lseek(fd, 0, SEEK_SET);
    zwp_virtual_keyboard_v1_keymap(keyboard_, WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1,
        fd, static_cast<uint32_t>(size));
    ::close(fd);
    if (auto* waylandApp =
            qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()) {
        if (wl_display* display = waylandApp->display()) {
            wl_display_flush(display);
        }
    }
    return true;
}

std::uint32_t VirtualKeyboardClient::timestampMs() noexcept {
    using namespace std::chrono;
    return static_cast<std::uint32_t>(
        duration_cast<milliseconds>(steady_clock::now().time_since_epoch())
            .count());
}

void VirtualKeyboardClient::emitKeyEvent(std::uint32_t evdevCode,
    bool pressed) {
    if (!ensureKeyboard()) {
        return;
    }
    const std::uint32_t state = pressed ? WL_KEYBOARD_KEY_STATE_PRESSED
                                        : WL_KEYBOARD_KEY_STATE_RELEASED;
    zwp_virtual_keyboard_v1_key(keyboard_, timestampMs(), evdevCode, state);
    if (xkbState_) {
        xkb_state_update_key(xkbState_, evdevCode + 8,
            pressed ? XKB_KEY_DOWN : XKB_KEY_UP);
        const xkb_mod_mask_t depressed =
            xkb_state_serialize_mods(xkbState_, XKB_STATE_MODS_DEPRESSED);
        const xkb_mod_mask_t latched =
            xkb_state_serialize_mods(xkbState_, XKB_STATE_MODS_LATCHED);
        const xkb_mod_mask_t locked =
            xkb_state_serialize_mods(xkbState_, XKB_STATE_MODS_LOCKED);
        const xkb_layout_index_t group =
            xkb_state_serialize_layout(xkbState_, XKB_STATE_LAYOUT_EFFECTIVE);
        zwp_virtual_keyboard_v1_modifiers(
            keyboard_, depressed, latched, locked, group);
    }
    if (auto* waylandApp =
            qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()) {
        if (wl_display* display = waylandApp->display()) {
            wl_display_flush(display);
        }
    }
}

void VirtualKeyboardClient::keyDown(int evdevCode) {
    if (evdevCode <= 0) {
        return;
    }
    emitKeyEvent(static_cast<std::uint32_t>(evdevCode), true);
}

void VirtualKeyboardClient::keyUp(int evdevCode) {
    if (evdevCode <= 0) {
        return;
    }
    emitKeyEvent(static_cast<std::uint32_t>(evdevCode), false);
}

void VirtualKeyboardClient::sendKey(int evdevCode, bool shift, bool ctrl,
    bool alt, bool meta) {
    if (evdevCode <= 0 || !ensureKeyboard()) {
        return;
    }
    if (ctrl) emitKeyEvent(KEY_LEFTCTRL, true);
    if (meta) emitKeyEvent(KEY_LEFTMETA, true);
    if (alt) emitKeyEvent(KEY_LEFTALT, true);
    if (shift) emitKeyEvent(KEY_LEFTSHIFT, true);

    emitKeyEvent(static_cast<std::uint32_t>(evdevCode), true);
    emitKeyEvent(static_cast<std::uint32_t>(evdevCode), false);

    if (shift) emitKeyEvent(KEY_LEFTSHIFT, false);
    if (alt) emitKeyEvent(KEY_LEFTALT, false);
    if (meta) emitKeyEvent(KEY_LEFTMETA, false);
    if (ctrl) emitKeyEvent(KEY_LEFTCTRL, false);
}

} // namespace pane::osk
