#include "pane/shell/NetworkControl.hpp"
#include <QDBusArgument>
#include <QVariantMap>
namespace pane::shell {
NetworkControl::NetworkControl(QObject* parent)
    : SettingsClient{QStringLiteral("Network"), parent},
      networks_{new KeyedListModel{QStringLiteral("ssid"), this}} {
    watch("WifiAvailableChanged", SLOT(reloadState()));
    watch("WifiEnabledChanged", SLOT(reloadState()));
    watch("ActiveNetworkChanged", SLOT(reloadState()));
    watch("NetworksChanged", SLOT(reloadNetworks()));
    reload();
}
void NetworkControl::reload() {
    reloadState();
    reloadNetworks();
}
void NetworkControl::reloadState() {
    available_ = call("GetWifiAvailable").toBool();
    enabled_ = call("GetWifiEnabled").toBool();
    const QVariant active = call("GetActiveNetwork");
    const QVariantMap map = qdbus_cast<QVariantMap>(active);
    activeSsid_ = map.value(QStringLiteral("ssid")).toString();
    activeState_ = map.value(QStringLiteral("state"), QStringLiteral("disconnected")).toString();
    Q_EMIT stateChanged();
}
void NetworkControl::reloadNetworks() {
    networks_->setRows(callMapList("GetNetworks"));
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
void NetworkControl::disconnectNetwork() {
    call("Disconnect");
}
}
