// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/NetworkControl.hpp"
#include <QCoreApplication>
#include <QDBusArgument>
#include <QFileInfo>
#include <QProcess>
#include <QVariantMap>
namespace pane::shell {
NetworkControl::NetworkControl(QObject* parent)
    : SettingsClient{QStringLiteral("Network"), parent},
      networks_{new KeyedListModel{QStringLiteral("ssid"), this}} {
    watch("WifiAvailableChanged", SLOT(reloadState()));
    watch("WifiEnabledChanged", SLOT(reloadState()));
    watch("ActiveNetworkChanged", SLOT(reloadState()));
    watch("NetworksChanged", SLOT(reloadNetworks()));
    watch("PasswordRequested", SLOT(reloadState()));
    watch("PasswordRequestEnded", SLOT(reloadState()));
    watch("ScanningChanged", SLOT(reloadScanning()));
    reload();
}
void NetworkControl::reload() {
    reloadState();
    reloadNetworks();
    reloadScanning();
}
void NetworkControl::reloadState() {
    available_ = call("GetWifiAvailable").toBool();
    enabled_ = call("GetWifiEnabled").toBool();
    const QVariant active = call("GetActiveNetwork");
    const QVariantMap map = qdbus_cast<QVariantMap>(active);
    activeSsid_ = map.value(QStringLiteral("ssid")).toString();
    activeState_ = map.value(QStringLiteral("state"), QStringLiteral("disconnected")).toString();
    activeStrength_ = map.value(QStringLiteral("strength")).toInt();
    passwordRequestSsid_ = call("GetPasswordRequest").toString();
    Q_EMIT stateChanged();
}
void NetworkControl::reloadNetworks() {
    networks_->setRows(callMapList("GetNetworks"));
}
void NetworkControl::reloadScanning() {
    const bool scanning = call("GetScanning").toBool();
    if (scanning != scanning_) {
        scanning_ = scanning;
        Q_EMIT scanningChanged();
    }
}
void NetworkControl::setEnabled(bool enabled) {
    call("SetWifiEnabled", {enabled});
}
void NetworkControl::scan() {
    call("RequestScan");
}
bool NetworkControl::connectTo(const QString& ssid, const QString& password) {
    return call("Connect", {ssid, password}).toBool();
}
bool NetworkControl::connectHidden(const QString& ssid, const QString& security, const QString& password) {
    return call("ConnectHidden", {ssid, security, password}).toBool();
}
void NetworkControl::disconnectNetwork() {
    call("Disconnect");
}
bool NetworkControl::providePassword(const QString& password) {
    return call("ProvidePassword", {passwordRequestSsid_, password}).toBool();
}
void NetworkControl::cancelPasswordRequest() {
    call("CancelPasswordRequest", {passwordRequestSsid_});
}
bool NetworkControl::forget(const QString& uuid) {
    return call("ForgetConnection", {uuid}).toBool();
}
QVariantMap NetworkControl::details(const QString& uuid) {
    return qdbus_cast<QVariantMap>(call("GetConnectionDetails", {uuid}));
}
bool NetworkControl::openSettings(const QString& uuid, const QString& ssid) {
    // The settings application is built next to the shell; installed, it
    // is on PATH like the shell itself.
    QString program = QCoreApplication::applicationDirPath() + QStringLiteral("/pane-settings");
    if (!QFileInfo{program}.isExecutable()) program = QStringLiteral("pane-settings");
    QStringList args{QStringLiteral("--page"), QStringLiteral("network")};
    if (!uuid.isEmpty()) args << QStringLiteral("--connection") << uuid;
    else if (!ssid.isEmpty()) args << QStringLiteral("--new-wifi") << ssid;
    return QProcess::startDetached(program, args);
}
}
