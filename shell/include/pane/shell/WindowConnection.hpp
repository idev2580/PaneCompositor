// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QWaylandClientExtension>
#include <QString>
#include <vector>
#include <memory>
#include <optional>
#include "foreign-toplevel-client.h"
namespace pane::shell {
class WindowModel;
class WindowConnection final : public QWaylandClientExtension {
public:
    struct Window {
        WindowConnection* connection;
        zwlr_foreign_toplevel_handle_v1* handle;
        int id;
        QString title;
        QString appId;
        bool active{};
        std::optional<bool> pendingActive{};
        bool maximized{};
        bool minimized{};
        bool fullscreen{};
        bool ready{};
    };
    explicit WindowConnection(WindowModel& model);
    ~WindowConnection() override;
    const wl_interface* extensionInterface() const override;
    void bind(wl_registry* registry, int id, int version) override;
    const std::vector<std::unique_ptr<Window>>& windows() const { return windows_; }
    Window* find(int id) const;
private:
    static void handleToplevel(void*, zwlr_foreign_toplevel_manager_v1*, zwlr_foreign_toplevel_handle_v1*);
    static void handleFinished(void*, zwlr_foreign_toplevel_manager_v1*);
    static const zwlr_foreign_toplevel_handle_v1_listener windowListener_;
    WindowModel& model_;
    zwlr_foreign_toplevel_manager_v1* manager_{};
    int nextId_{};
    std::vector<std::unique_ptr<Window>> windows_;
};
}
