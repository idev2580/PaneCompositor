// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/WindowConnection.hpp"
#include "pane/shell/WindowModel.hpp"
#include <algorithm>
namespace pane::shell {
const zwlr_foreign_toplevel_handle_v1_listener WindowConnection::windowListener_ = {
    [](void* data, auto*, const char* title) { static_cast<Window*>(data)->title = QString::fromUtf8(title); },
    [](void* data, auto*, const char* id) { static_cast<Window*>(data)->appId = QString::fromUtf8(id); },
    [](void*, auto*, wl_output*) {},
    [](void*, auto*, wl_output*) {},
    [](void* data, auto*, wl_array* states) {
        auto& window = *static_cast<Window*>(data);
        window.pendingActive = false;
        window.maximized = false;
        window.minimized = false;
        window.fullscreen = false;
        const auto* values = static_cast<const uint32_t*>(states->data);
        for (std::size_t i = 0; i < states->size / sizeof(uint32_t); ++i) {
            if (values[i] == ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_ACTIVATED) window.pendingActive = true;
            if (values[i] == ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_MAXIMIZED) window.maximized = true;
            if (values[i] == ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_MINIMIZED) window.minimized = true;
            if (values[i] == ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_FULLSCREEN) window.fullscreen = true;
        }
    },
    [](void* data, auto*) {
        auto& window = *static_cast<Window*>(data);
        // Only a completed state update can move the single seat's focus.
        // A title-only done must never reclaim it from another handle.
        if (window.pendingActive.has_value()) {
            window.active = *window.pendingActive;
            window.pendingActive.reset();
            if (window.active) {
                for (auto& other : window.connection->windows_)
                    if (other.get() != &window) other->active = false;
            }
        }
        window.ready = true;
        Q_EMIT window.connection->model_.changed();
    },
    [](void* data, auto* handle) {
        auto* window = static_cast<Window*>(data);
        auto& connection = *window->connection;
        zwlr_foreign_toplevel_handle_v1_destroy(handle);
        std::erase_if(connection.windows_, [window](const auto& item) { return item.get() == window; });
        Q_EMIT connection.model_.changed();
    },
    [](void*, auto*, zwlr_foreign_toplevel_handle_v1*) {}
};
WindowConnection::WindowConnection(WindowModel& model) : QWaylandClientExtension{3}, model_{model} {
    connect(this, &QWaylandClientExtension::activeChanged, &model, &WindowModel::changed);
    initialize();
}
WindowConnection::~WindowConnection() {
    for (const auto& window : windows_) zwlr_foreign_toplevel_handle_v1_destroy(window->handle);
    if (manager_) zwlr_foreign_toplevel_manager_v1_destroy(manager_);
}
const wl_interface* WindowConnection::extensionInterface() const { return &zwlr_foreign_toplevel_manager_v1_interface; }
void WindowConnection::bind(wl_registry* registry, int id, int version) {
    manager_ = static_cast<zwlr_foreign_toplevel_manager_v1*>(wl_registry_bind(registry,
        static_cast<uint32_t>(id), extensionInterface(), static_cast<uint32_t>(std::min(version, 3))));
    static const zwlr_foreign_toplevel_manager_v1_listener listener{handleToplevel, handleFinished};
    zwlr_foreign_toplevel_manager_v1_add_listener(manager_, &listener, this);
}
void WindowConnection::handleToplevel(void* data, zwlr_foreign_toplevel_manager_v1*, zwlr_foreign_toplevel_handle_v1* handle) {
    auto& connection = *static_cast<WindowConnection*>(data);
    auto window = std::make_unique<Window>(Window{&connection, handle, connection.nextId_++, {}, {}});
    zwlr_foreign_toplevel_handle_v1_add_listener(handle, &windowListener_, window.get());
    connection.windows_.push_back(std::move(window));
}
void WindowConnection::handleFinished(void* data, zwlr_foreign_toplevel_manager_v1* manager) {
    auto& connection = *static_cast<WindowConnection*>(data);
    for (const auto& window : connection.windows_) zwlr_foreign_toplevel_handle_v1_destroy(window->handle);
    connection.windows_.clear();
    zwlr_foreign_toplevel_manager_v1_destroy(manager);
    connection.manager_ = nullptr;
    Q_EMIT connection.model_.changed();
}
WindowConnection::Window* WindowConnection::find(int id) const {
    for (const auto& window : windows_) if (window->id == id) return window.get();
    return nullptr;
}
}
