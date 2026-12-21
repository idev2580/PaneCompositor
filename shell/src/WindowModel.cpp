// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/WindowModel.hpp"
#include "pane/shell/CompositorWindows.hpp"
#include "pane/shell/WindowConnection.hpp"
#include <QGuiApplication>
#include <QtGui/qguiapplication_platform.h>
namespace pane::shell {
namespace {
QString appKey(QString value) {
    if (value.endsWith(".desktop", Qt::CaseInsensitive)) value.chop(8);
    return value.toCaseFolded();
}
}
WindowModel::WindowModel(QObject* parent)
    : QObject{parent}
    , connection_{std::make_unique<WindowConnection>(*this)}
    , compositor_{std::make_unique<CompositorWindows>(this)} {}
WindowModel::~WindowModel() = default;
bool WindowModel::available() const { return connection_->isActive(); }
QVariantList WindowModel::windows() const {
    QVariantList result;
    for (const auto& window : connection_->windows()) {
        if (!window->ready) continue;
        result.push_back(QVariantMap{{"id", window->id}, {"title", window->title},
            {"appId", window->appId}, {"active", window->active},
            {"maximized", window->maximized}, {"minimized", window->minimized},
            {"fullscreen", window->fullscreen}});
    }
    return result;
}
QVariantList WindowModel::groups() const {
    QVariantList result;
    for (const auto& value : windows()) {
        const auto window = value.toMap();
        const auto id = window.value("appId").toString();
        // Missing app IDs must not collapse unrelated windows into one app.
        const auto key = id.isEmpty() ? QString::number(window.value("id").toInt()) : appKey(id);
        int group = -1;
        for (qsizetype i = 0; i < result.size(); ++i)
            if (result[i].toMap().value("key").toString() == key) group = static_cast<int>(i);
        if (group < 0) {
            result.push_back(QVariantMap{{"key", key}, {"appId", id}, {"active", false}, {"windows", QVariantList{}}});
            group = static_cast<int>(result.size() - 1);
        }
        auto item = result[group].toMap();
        auto members = item.value("windows").toList(); members.push_back(window);
        item["windows"] = members;
        item["active"] = item.value("active").toBool() || window.value("active").toBool();
        result[group] = item;
    }
    return result;
}
void WindowModel::activate(int id) {
    auto* native = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    if (auto* window = connection_->find(id); window && native && native->seat())
        zwlr_foreign_toplevel_handle_v1_activate(window->handle, native->seat());
}
void WindowModel::close(int id) {
    if (auto* window = connection_->find(id)) zwlr_foreign_toplevel_handle_v1_close(window->handle);
}
void WindowModel::setMaximized(int id, bool maximized) {
    auto* window = connection_->find(id);
    if (!window) return;
    if (maximized) zwlr_foreign_toplevel_handle_v1_set_maximized(window->handle);
    else zwlr_foreign_toplevel_handle_v1_unset_maximized(window->handle);
}
void WindowModel::setMinimized(int id, bool minimized) {
    auto* window = connection_->find(id);
    if (!window) return;
    if (minimized) zwlr_foreign_toplevel_handle_v1_set_minimized(window->handle);
    else zwlr_foreign_toplevel_handle_v1_unset_minimized(window->handle);
}
bool WindowModel::centerWindow(int id) {
    auto* window = connection_->find(id);
    if (!window) return false;
    return compositor_->centerWindow(window->appId, window->title);
}
bool WindowModel::isRunning(const QString& appId) const {
    for (const auto& window : connection_->windows())
        if (window->ready && !appId.isEmpty() && appKey(window->appId) == appKey(appId)) return true;
    return false;
}
}
