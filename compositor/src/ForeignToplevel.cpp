// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/ForeignToplevel.hpp"
#include "pane/Server.hpp"
#include "pane/View.hpp"
#include "pane/Wlroots.hpp"
namespace pane {
ForeignToplevel::ForeignToplevel(Server& server, View& view)
    : server_{server}, view_{view},
      titleListener_{this, &ForeignToplevel::handleMetadata},
      appIdListener_{this, &ForeignToplevel::handleMetadata},
      activateListener_{this, &ForeignToplevel::handleActivate},
      closeListener_{this, &ForeignToplevel::handleClose},
      maximizeListener_{this, &ForeignToplevel::handleMaximize},
      minimizeListener_{this, &ForeignToplevel::handleMinimize} {}
std::unique_ptr<ForeignToplevel> ForeignToplevel::create(Server& server, View& view,
        wlr_foreign_toplevel_manager_v1* manager) {
    auto item = std::unique_ptr<ForeignToplevel>{new ForeignToplevel{server, view}};
    item->handle_ = wlr_foreign_toplevel_handle_v1_create(manager);
    if (!item->handle_) return nullptr;
    item->titleListener_.connect(view.titleChanged());
    item->appIdListener_.connect(view.appIdChanged());
    item->activateListener_.connect(item->handle_->events.request_activate);
    item->closeListener_.connect(item->handle_->events.request_close);
    item->maximizeListener_.connect(item->handle_->events.request_maximize);
    item->minimizeListener_.connect(item->handle_->events.request_minimize);
    item->update();
    return item;
}
ForeignToplevel::~ForeignToplevel() {
    titleListener_.disconnect();
    appIdListener_.disconnect();
    activateListener_.disconnect();
    closeListener_.disconnect();
    maximizeListener_.disconnect();
    minimizeListener_.disconnect();
    if (handle_) wlr_foreign_toplevel_handle_v1_destroy(handle_);
}
void ForeignToplevel::update() {
    const char* title = view_.title();
    const char* appId = view_.appId();
    wlr_foreign_toplevel_handle_v1_set_title(handle_, title ? title : "");
    wlr_foreign_toplevel_handle_v1_set_app_id(handle_, appId ? appId : "");
    wlr_foreign_toplevel_handle_v1_set_maximized(handle_, view_.maximizedState());
    wlr_foreign_toplevel_handle_v1_set_minimized(handle_, view_.minimized());
    wlr_foreign_toplevel_handle_v1_set_fullscreen(handle_, view_.fullscreenState());
}
void ForeignToplevel::setActive(bool active) {
    wlr_foreign_toplevel_handle_v1_set_activated(handle_, active);
}
void ForeignToplevel::handleMetadata(wl_listener* listener, void*) {
    SignalListener::owner<ForeignToplevel>(listener).update();
}
void ForeignToplevel::handleActivate(wl_listener* listener, void* data) {
    auto& item = SignalListener::owner<ForeignToplevel>(listener);
    auto* event = static_cast<wlr_foreign_toplevel_handle_v1_activated_event*>(data);
    if (event->seat != item.server_.seat()) return;
    // Activating a minimized window from a taskbar restores it first.
    item.view_.setMinimized(false);
    item.view_.focus(item.view_.surface());
}
void ForeignToplevel::handleClose(wl_listener* listener, void*) {
    SignalListener::owner<ForeignToplevel>(listener).view_.close();
}
void ForeignToplevel::handleMaximize(wl_listener* listener, void* data) {
    auto& item = SignalListener::owner<ForeignToplevel>(listener);
    auto* event = static_cast<wlr_foreign_toplevel_handle_v1_maximized_event*>(data);
    item.view_.setMaximized(event->maximized);
}
void ForeignToplevel::handleMinimize(wl_listener* listener, void* data) {
    auto& item = SignalListener::owner<ForeignToplevel>(listener);
    auto* event = static_cast<wlr_foreign_toplevel_handle_v1_minimized_event*>(data);
    item.view_.setMinimized(event->minimized);
}
}
