#include "pane/shell/NetworkControl.hpp"
#include <QDBusArgument>
#include <QVariantMap>
namespace pane::shell {
NetworkControl::NetworkControl(QObject* parent) : SettingsClient{QStringLiteral("Network"), parent} {
    watch("WifiAvailableChanged");
    watch("WifiEnabledChanged");
    watch("ActiveNetworkChanged");
    watch("NetworksChanged");
    reload();
}
void NetworkControl::reload() {
    available_ = call("GetWifiAvailable").toBool();
    enabled_ = call("GetWifiEnabled").toBool();
    const QVariant active = call("GetActiveNetwork");
    const QVariantMap map = qdbus_cast<QVariantMap>(active);
    activeSsid_ = map.value(QStringLiteral("ssid")).toString();
    activeState_ = map.value(QStringLiteral("state"), QStringLiteral("disconnected")).toString();
    Q_EMIT stateChanged();
    networks_ = callMapList("GetNetworks");
    Q_EMIT networksChanged();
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
