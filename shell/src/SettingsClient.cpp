// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/SettingsClient.hpp"
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QVariantMap>
namespace pane::shell {
namespace {
constexpr const char* serviceName = "org.pane.Settings";
}
SettingsClient::SettingsClient(const QString& objectName, QObject* parent)
    : QObject{parent}, objectName_{objectName} {
    iface_ = new QDBusInterface{QString::fromLatin1(serviceName), path(),
        QStringLiteral("org.pane.Settings.") + objectName_,
        QDBusConnection::sessionBus(), this};
    connect(QDBusConnection::sessionBus().interface(),
        &QDBusConnectionInterface::serviceOwnerChanged, this,
        &SettingsClient::onServiceOwnerChanged);
}
QString SettingsClient::path() const {
    return QStringLiteral("/org/pane/Settings/") + objectName_;
}
void SettingsClient::watch(const char* signal) {
    watch(signal, SLOT(onWatchedSignal()));
}
void SettingsClient::watch(const char* signal, const char* slot) {
    QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName), path(),
        iface_->interface(), QString::fromLatin1(signal), this, slot);
}
QVariant SettingsClient::call(const char* method, const QVariantList& args) {
    const QDBusMessage reply = iface_->callWithArgumentList(
        QDBus::Block, QString::fromLatin1(method), args);
    const bool ok = reply.type() == QDBusMessage::ReplyMessage;
    setDaemonAvailable(ok);
    if (!ok || reply.arguments().isEmpty()) return {};
    return reply.arguments().constFirst();
}
QVariantList SettingsClient::callMapList(const char* method, const QVariantList& args) {
    const QVariant value = call(method, args);
    QVariantList result;
    if (!value.canConvert<QDBusArgument>()) return result;
    const auto argument = value.value<QDBusArgument>();
    argument.beginArray();
    while (!argument.atEnd()) {
        QVariantMap map;
        argument >> map;
        result.append(map);
    }
    argument.endArray();
    return result;
}
void SettingsClient::onWatchedSignal() {
    reload();
}
void SettingsClient::onServiceOwnerChanged(const QString& name, const QString&, const QString&) {
    if (name == QString::fromLatin1(serviceName)) reload();
}
void SettingsClient::setDaemonAvailable(bool available) {
    if (daemonAvailable_ == available) return;
    daemonAvailable_ = available;
    Q_EMIT daemonAvailableChanged();
}
}
