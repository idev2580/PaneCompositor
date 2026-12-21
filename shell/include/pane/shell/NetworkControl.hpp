// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include "pane/shell/KeyedListModel.hpp"
#include "pane/shell/SettingsClient.hpp"
#include <QVariantMap>
namespace pane::shell {
// QML-facing Wi-Fi control backed by org.pane.Settings.Network.
// networks rows (keyed by ssid): {ssid, strength, secured, needsPassword,
// passwordKind, enterprise, known, uuid (saved profile or ""), active,
// state ("connecting"/"connected"/""), error (last failure text or "")}.
// scanning is true while the daemon waits for a scan it asked for.
// passwordRequestSsid names a network whose password NetworkManager asked
// for (e.g. one saved by Plasma); answer with providePassword/cancelPasswordRequest.
class NetworkControl final : public SettingsClient {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY stateChanged)
    Q_PROPERTY(bool enabled READ enabled NOTIFY stateChanged)
    Q_PROPERTY(QString activeSsid READ activeSsid NOTIFY stateChanged)
    Q_PROPERTY(QString activeState READ activeState NOTIFY stateChanged)
    Q_PROPERTY(int activeStrength READ activeStrength NOTIFY stateChanged)
    Q_PROPERTY(QAbstractItemModel* networks READ networks CONSTANT)
    Q_PROPERTY(QString passwordRequestSsid READ passwordRequestSsid NOTIFY stateChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
public:
    explicit NetworkControl(QObject* parent = nullptr);
    bool available() const { return available_; }
    bool enabled() const { return enabled_; }
    QString activeSsid() const { return activeSsid_; }
    QString activeState() const { return activeState_; }
    int activeStrength() const { return activeStrength_; }
    QAbstractItemModel* networks() const { return networks_; }
    QString passwordRequestSsid() const { return passwordRequestSsid_; }
    bool scanning() const { return scanning_; }
    Q_INVOKABLE void setEnabled(bool enabled);
    Q_INVOKABLE void scan();
    // Uses the saved profile when one exists; password is for new networks.
    Q_INVOKABLE bool connectTo(const QString& ssid, const QString& password);
    // security: "none", "psk", "sae" or "wep".
    Q_INVOKABLE bool connectHidden(const QString& ssid, const QString& security, const QString& password);
    Q_INVOKABLE void disconnectNetwork();
    Q_INVOKABLE bool providePassword(const QString& password);
    Q_INVOKABLE void cancelPasswordRequest();
    // Deletes the saved profile uuid (Forget).
    Q_INVOKABLE bool forget(const QString& uuid);
    // Current details of the saved profile uuid (GetConnectionDetails).
    Q_INVOKABLE QVariantMap details(const QString& uuid);
    // Opens the settings application on its Network page: on the saved
    // profile uuid when given, else on a new profile for ssid (for networks
    // the panel cannot set up, such as 802.1X ones).
    Q_INVOKABLE bool openSettings(const QString& uuid, const QString& ssid);
Q_SIGNALS:
    void stateChanged();
    void scanningChanged();
protected:
    void reload() override;
private Q_SLOTS:
    void reloadState();
    void reloadNetworks();
    void reloadScanning();
private:
    bool available_{false};
    bool enabled_{false};
    QString activeSsid_;
    QString activeState_;
    int activeStrength_{0};
    QString passwordRequestSsid_;
    bool scanning_{false};
    KeyedListModel* networks_;
};
}
