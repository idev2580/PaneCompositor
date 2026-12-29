// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/TrayWatcher.hpp"
#include "pane/shell/TrayItem.hpp"
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusMessage>

namespace pane::shell {
namespace {
const QString watcher = "org.kde.StatusNotifierWatcher";
const QString path = "/StatusNotifierWatcher";
const QString properties = "org.freedesktop.DBus.Properties";
}

TrayWatcher::TrayWatcher()
    : services(watcher, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForUnregistration) {
    connect(&services, &QDBusServiceWatcher::serviceUnregistered, this, [this](const QString& name) {
        if (name == watcher) {
            for (const auto& id : registered()) remove(id);
            start();
            return;
        }
        for (const auto& id : registered())
            if (id.startsWith(name + '/')) remove(id);
    });
    start();
}

void TrayWatcher::start() {
    auto bus = QDBusConnection::sessionBus();
    const int request = ++generation;
    owner = bus.registerService(watcher);
    if (owner) {
        if (!bus.registerObject(path, this, QDBusConnection::ExportAllSlots |
                QDBusConnection::ExportAllSignals | QDBusConnection::ExportScriptableProperties))
            qWarning("Unable to export StatusNotifierWatcher");
        return;
    }
    // A session may already provide the watcher. Subscribe before taking its snapshot.
    const QString host = "org.kde.StatusNotifierHost-" + QString::number(QCoreApplication::applicationPid());
    bus.registerService(host);
    bus.connect(watcher, path, watcher, "StatusNotifierItemRegistered", this, SLOT(add(QString)));
    bus.connect(watcher, path, watcher, "StatusNotifierItemUnregistered", this, SLOT(remove(QString)));
    auto registration = QDBusMessage::createMethodCall(watcher, path, watcher, "RegisterStatusNotifierHost");
    bus.asyncCall(registration << host);
    auto get = QDBusMessage::createMethodCall(watcher, path, properties, "Get");
    auto* call = new QDBusPendingCallWatcher(bus.asyncCall(get << watcher << "RegisteredStatusNotifierItems"), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, request, call] {
        call->deleteLater();
        QDBusPendingReply<QDBusVariant> reply = *call;
        if (request != generation || reply.isError()) return;
        for (const auto& id : reply.value().variant().toStringList()) add(id);
    });
}

void TrayWatcher::RegisterStatusNotifierHost(const QString&) {
    Q_EMIT StatusNotifierHostRegistered();
}

void TrayWatcher::RegisterStatusNotifierItem(const QString& service) {
    if (service.isEmpty()) return;
    add(service.startsWith('/') ? message().service() + service : service + "/StatusNotifierItem");
}

void TrayWatcher::add(const QString& id) {
    const auto split = id.indexOf('/');
    if (split <= 0 || entries.contains(id)) return;
    const auto name = id.left(split);
    services.addWatchedService(name);
    auto* item = new TrayItem(name, id.mid(split), this);
    entries.insert(id, item);
    connect(item, &TrayItem::visibilityChanged, this, &TrayWatcher::itemsChanged);
    if (owner) Q_EMIT StatusNotifierItemRegistered(id);
    Q_EMIT itemsChanged();
}

void TrayWatcher::remove(const QString& id) {
    auto* item = entries.take(id);
    if (!item) return;
    const auto name = id.section('/', 0, 0);
    const auto next = entries.lowerBound(name + '/');
    if (next == entries.end() || !next.key().startsWith(name + '/'))
        services.removeWatchedService(name);
    Q_EMIT item->removed();
    Q_EMIT itemsChanged();
    if (owner) Q_EMIT StatusNotifierItemUnregistered(id);
    item->deleteLater();
}

QVariantList TrayWatcher::items() const {
    QVariantList result;
    for (auto* item : entries)
        if (item->visible) result.append(QVariant::fromValue(item));
    return result;
}
}
