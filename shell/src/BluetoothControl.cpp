#include "pane/shell/BluetoothControl.hpp"
#include <QDBusConnection>
#include <QDBusInterface>
namespace pane::shell {
BluetoothControl::BluetoothControl(QObject* parent)
    : SettingsClient{QStringLiteral("Bluetooth"), parent},
      devices_{new KeyedListModel{QStringLiteral("address"), this}} {
    watch("AvailableChanged", SLOT(reloadState()));
    watch("PoweredChanged", SLOT(reloadState()));
    watch("DiscoveringChanged", SLOT(reloadState()));
    watch("DevicesChanged", SLOT(reloadDevices()));
    QDBusConnection::sessionBus().connect(iface()->service(), path(), iface()->interface(),
        QStringLiteral("PairingRequested"), this,
        SLOT(onPairingRequested(QString, QString, QString, QString)));
    QDBusConnection::sessionBus().connect(iface()->service(), path(), iface()->interface(),
        QStringLiteral("PairingCancelled"), this, SLOT(onPairingCancelled()));
    reload();
}
void BluetoothControl::reload() {
    reloadState();
    reloadDevices();
}
void BluetoothControl::reloadState() {
    available_ = call("GetAvailable").toBool();
    powered_ = call("GetPowered").toBool();
    discovering_ = call("GetDiscovering").toBool();
    Q_EMIT stateChanged();
}
void BluetoothControl::reloadDevices() {
    devices_->setRows(callMapList("GetDevices"));
    int connected = 0;
    for (const QVariantMap& row : devices_->rows()) {
        if (row.value(QStringLiteral("connected")).toBool()) ++connected;
    }
    if (connected != connectedCount_) {
        connectedCount_ = connected;
        Q_EMIT connectedCountChanged();
    }
}
void BluetoothControl::setPowered(bool powered) { call("SetPowered", {powered}); }
void BluetoothControl::startDiscovery() { call("StartDiscovery"); }
void BluetoothControl::stopDiscovery() { call("StopDiscovery"); }
void BluetoothControl::pair(const QString& address) { call("Pair", {address}); }
void BluetoothControl::connectDevice(const QString& address) { call("Connect", {address}); }
void BluetoothControl::disconnectDevice(const QString& address) { call("Disconnect", {address}); }
void BluetoothControl::forget(const QString& address) { call("Forget", {address}); }
void BluetoothControl::replyPairing(bool accept) {
    const QString address = pairingRequest_.value(QStringLiteral("address")).toString();
    if (!address.isEmpty() && pairingRequest_.value(QStringLiteral("kind")) != QStringLiteral("display"))
        call("ReplyPairing", {address, accept});
    onPairingCancelled();
}
void BluetoothControl::onPairingRequested(const QString& address, const QString& name, const QString& kind, const QString& passkey) {
    pairingRequest_ = {{QStringLiteral("address"), address}, {QStringLiteral("name"), name},
        {QStringLiteral("kind"), kind}, {QStringLiteral("passkey"), passkey}};
    Q_EMIT pairingRequestChanged();
}
void BluetoothControl::onPairingCancelled() {
    if (pairingRequest_.isEmpty()) return;
    pairingRequest_.clear();
    Q_EMIT pairingRequestChanged();
}
}
