// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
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
    // A request from a previous daemon instance cannot be answered.
    onPairingCancelled();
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
    // A pairing question ends by itself once its pairing is over:
    // - a shown passkey/PIN ("display") has nothing to answer, so it ends
    //   when the device's paired state changed, or when the pairing Pane
    //   started for it ended (paired or failed);
    // - other pairing questions end when the device became paired.
    // A "service" question and a device that was already paired keep
    // the question until it is answered or BlueZ cancels it: the daemon
    // still waits for the answer.
    const QString asking = pairingRequest_.value(QStringLiteral("address")).toString();
    const QString kind = pairingRequest_.value(QStringLiteral("kind")).toString();
    if (!asking.isEmpty() && kind != QStringLiteral("service")) {
        for (const QVariantMap& row : devices_->rows()) {
            if (row.value(QStringLiteral("address")).toString() != asking) continue;
            const bool paired = row.value(QStringLiteral("paired")).toBool();
            const bool pairing = row.value(QStringLiteral("state")).toString() == QStringLiteral("pairing");
            if (kind == QStringLiteral("display")
                    ? paired != requestDeviceWasPaired_ || (requestDeviceWasPairing_ && !pairing)
                    : !requestDeviceWasPaired_ && paired && !pairing) {
                onPairingCancelled();
            }
            break;
        }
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
    const QString kind = pairingRequest_.value(QStringLiteral("kind")).toString();
    if (!address.isEmpty()) {
        if (kind == QStringLiteral("display") || !accept) call("CancelPairing", {address});
        else call("ReplyPairing", {address, true});
    }
    onPairingCancelled();
}
bool BluetoothControl::providePairingCode(const QString& code) {
    const QString address = pairingRequest_.value(QStringLiteral("address")).toString();
    if (address.isEmpty() || !call("ProvidePairingCode", {address, code}).toBool()) return false;
    onPairingCancelled();
    return true;
}
void BluetoothControl::onPairingRequested(const QString& address, const QString& name, const QString& kind, const QString& passkey) {
    pairingRequest_ = {{QStringLiteral("address"), address}, {QStringLiteral("name"), name},
        {QStringLiteral("kind"), kind}, {QStringLiteral("passkey"), passkey}};
    requestDeviceWasPaired_ = false;
    requestDeviceWasPairing_ = false;
    for (const QVariantMap& row : devices_->rows()) {
        if (row.value(QStringLiteral("address")).toString() == address) {
            requestDeviceWasPaired_ = row.value(QStringLiteral("paired")).toBool();
            requestDeviceWasPairing_ =
                row.value(QStringLiteral("state")).toString() == QStringLiteral("pairing");
            break;
        }
    }
    Q_EMIT pairingRequestChanged();
}
void BluetoothControl::onPairingCancelled() {
    if (pairingRequest_.isEmpty()) return;
    pairingRequest_.clear();
    Q_EMIT pairingRequestChanged();
}
}
