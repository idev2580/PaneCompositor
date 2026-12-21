// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "PowerProfiles.hpp"
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>

namespace pane {
namespace {
const QString service = QStringLiteral("org.freedesktop.UPower.PowerProfiles");
const QString path = QStringLiteral("/org/freedesktop/UPower/PowerProfiles");
const QString properties = QStringLiteral("org.freedesktop.DBus.Properties");

QDBusMessage request(const QString& method) {
    auto message = QDBusMessage::createMethodCall(service, path, properties, method);
    message << service;
    return message;
}
}

PowerProfiles::PowerProfiles() {
    auto bus = QDBusConnection::systemBus();
    auto* watcher = new QDBusServiceWatcher(service, bus,
        QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, &PowerProfiles::refresh);
    bus.connect(service, path, properties, QStringLiteral("PropertiesChanged"),
        this, SLOT(refresh()));
    refresh();
}

void PowerProfiles::refresh() {
    auto* pending = new QDBusPendingCallWatcher(
        QDBusConnection::systemBus().asyncCall(request(QStringLiteral("GetAll"))), this);
    connect(pending, &QDBusPendingCallWatcher::finished, this, [this, pending] {
        const QDBusPendingReply<QVariantMap> reply = *pending;
        pending->deleteLater();
        ids_.clear();
        labels_.clear();
        current_ = -1;
        if (!reply.isError()) {
            const auto values = reply.value();
            const auto profiles = qdbus_cast<QList<QVariantMap>>(values.value("Profiles"));
            for (const auto& profile : profiles) {
                const QString id = profile.value("Profile").toString();
                if (id == "power-saver") labels_ << tr("Power Saver");
                else if (id == "balanced") labels_ << tr("Balanced");
                else if (id == "performance") labels_ << tr("Performance");
                else continue;
                ids_ << id;
            }
            current_ = static_cast<int>(ids_.indexOf(values.value("ActiveProfile").toString()));
        }
        Q_EMIT changed();
    });
}

void PowerProfiles::select(int index) {
    if (busy_ || index < 0 || index >= ids_.size()) return;
    auto message = request(QStringLiteral("Set"));
    message << QStringLiteral("ActiveProfile") << QVariant::fromValue(QDBusVariant(ids_.at(index)));
    auto* pending = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(message), this);
    busy_ = true;
    Q_EMIT changed();
    connect(pending, &QDBusPendingCallWatcher::finished, this, [this, pending] {
        const QDBusPendingReply<> reply = *pending;
        pending->deleteLater();
        if (reply.isError()) qWarning() << "Cannot set power profile:" << reply.error().message();
        busy_ = false;
        refresh();
    });
}
}
