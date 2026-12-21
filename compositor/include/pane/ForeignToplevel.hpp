// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include "pane/SignalListener.hpp"
#include <memory>
struct wlr_foreign_toplevel_handle_v1;
struct wlr_foreign_toplevel_manager_v1;
namespace pane {
class Server;
class View;
class ForeignToplevel final {
public:
    static std::unique_ptr<ForeignToplevel> create(Server& server, View& view,
        wlr_foreign_toplevel_manager_v1* manager);
    ~ForeignToplevel();
    void update();
    void setActive(bool active);
private:
    ForeignToplevel(Server& server, View& view);
    static void handleMetadata(wl_listener*, void*);
    static void handleActivate(wl_listener*, void*);
    static void handleClose(wl_listener*, void*);
    static void handleMaximize(wl_listener*, void*);
    static void handleMinimize(wl_listener*, void*);
    Server& server_;
    View& view_;
    wlr_foreign_toplevel_handle_v1* handle_{};
    SignalListener titleListener_;
    SignalListener appIdListener_;
    SignalListener activateListener_;
    SignalListener closeListener_;
    SignalListener maximizeListener_;
    SignalListener minimizeListener_;
};
}
