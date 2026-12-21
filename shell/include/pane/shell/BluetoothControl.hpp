// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include "pane/shell/KeyedListModel.hpp"
#include "pane/shell/SettingsClient.hpp"
#include <QVariantMap>
namespace pane::shell {
// QML-facing Bluetooth control backed by org.pane.Settings.Bluetooth.
// devices rows (keyed by address): {address, name, icon, paired, connected}.
// pairingRequest is {address, name, kind, passkey} while the daemon's
// pairing agent waits for the user, and empty otherwise.
class BluetoothControl final : public SettingsClient {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY stateChanged)
    Q_PROPERTY(bool powered READ powered NOTIFY stateChanged)
    Q_PROPERTY(bool discovering READ discovering NOTIFY stateChanged)
    Q_PROPERTY(QAbstractItemModel* devices READ devices CONSTANT)
    // Number of devices currently connected.
    Q_PROPERTY(int connectedCount READ connectedCount NOTIFY connectedCountChanged)
    Q_PROPERTY(QVariantMap pairingRequest READ pairingRequest NOTIFY pairingRequestChanged)
public:
    explicit BluetoothControl(QObject* parent = nullptr);
    bool available() const { return available_; }
    bool powered() const { return powered_; }
    bool discovering() const { return discovering_; }
    QAbstractItemModel* devices() const { return devices_; }
    int connectedCount() const { return connectedCount_; }
    QVariantMap pairingRequest() const { return pairingRequest_; }
    Q_INVOKABLE void setPowered(bool powered);
    Q_INVOKABLE void startDiscovery();
    Q_INVOKABLE void stopDiscovery();
    Q_INVOKABLE void pair(const QString& address);
    Q_INVOKABLE void connectDevice(const QString& address);
    Q_INVOKABLE void disconnectDevice(const QString& address);
    Q_INVOKABLE void forget(const QString& address);
    Q_INVOKABLE bool providePairingCode(const QString& code);
    Q_INVOKABLE void replyPairing(bool accept);
Q_SIGNALS:
    void stateChanged();
    void pairingRequestChanged();
    void connectedCountChanged();
protected:
    void reload() override;
private Q_SLOTS:
    void reloadState();
    void reloadDevices();
    void onPairingRequested(const QString& address, const QString& name, const QString& kind, const QString& passkey);
    void onPairingCancelled();
private:
    bool available_{false};
    bool powered_{false};
    bool discovering_{false};
    KeyedListModel* devices_;
    int connectedCount_{0};
    QVariantMap pairingRequest_;
    // Whether the device of pairingRequest_ was paired when it asked: the
    // request ends by itself only when the device becomes paired.
    bool requestDeviceWasPaired_ = false;
    // Whether Pane itself was pairing that device when it asked.
    bool requestDeviceWasPairing_ = false;
};
}
