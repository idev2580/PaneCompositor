#pragma once
#include "pane/shell/KeyedListModel.hpp"
#include "pane/shell/SettingsClient.hpp"
namespace pane::shell {
// QML-facing Wi-Fi control backed by org.pane.Settings.Network.
// networks rows (keyed by ssid): {ssid, strength, secured, known, active}.
class NetworkControl final : public SettingsClient {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY stateChanged)
    Q_PROPERTY(bool enabled READ enabled NOTIFY stateChanged)
    Q_PROPERTY(QString activeSsid READ activeSsid NOTIFY stateChanged)
    Q_PROPERTY(QString activeState READ activeState NOTIFY stateChanged)
    Q_PROPERTY(QAbstractItemModel* networks READ networks CONSTANT)
public:
    explicit NetworkControl(QObject* parent = nullptr);
    bool available() const { return available_; }
    bool enabled() const { return enabled_; }
    QString activeSsid() const { return activeSsid_; }
    QString activeState() const { return activeState_; }
    QAbstractItemModel* networks() const { return networks_; }
    Q_INVOKABLE void setEnabled(bool enabled);
    Q_INVOKABLE void scan();
    // Uses the saved profile when one exists; password is for new networks.
    Q_INVOKABLE bool connectTo(const QString& ssid, const QString& password);
    Q_INVOKABLE void disconnectNetwork();
Q_SIGNALS:
    void stateChanged();
protected:
    void reload() override;
private Q_SLOTS:
    void reloadState();
    void reloadNetworks();
private:
    bool available_{false};
    bool enabled_{false};
    QString activeSsid_;
    QString activeState_;
    KeyedListModel* networks_;
};
}
