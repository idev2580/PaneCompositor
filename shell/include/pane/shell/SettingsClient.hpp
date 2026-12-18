#pragma once
#include <QObject>
#include <QString>
#include <QVariant>
#include <QVariantList>
class QDBusInterface;
namespace pane::shell {
// Shared base of the quick-control clients. Each subclass talks to one
// org.pane.Settings.<Name> object of the settings daemon on the session
// bus, re-reads everything it shows whenever one of the watched daemon
// signals fires or the daemon (re)appears, and exposes the result to
// QML. Same approach as ShellSettings, which predates this base.
class SettingsClient : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool daemonAvailable READ daemonAvailable NOTIFY daemonAvailableChanged)
public:
    bool daemonAvailable() const { return daemonAvailable_; }
Q_SIGNALS:
    void daemonAvailableChanged();
protected:
    SettingsClient(const QString& objectName, QObject* parent);
    // Re-reads the daemon state. Called on watched signals and daemon restarts.
    virtual void reload() = 0;
    // Subscribes a daemon signal so that it triggers reload().
    void watch(const char* signal);
    // Calls a method and returns its first reply argument (invalid on error).
    QVariant call(const char* method, const QVariantList& args = {});
    // Calls a method returning aa{sv} and converts it to a QML list of maps.
    QVariantList callMapList(const char* method, const QVariantList& args = {});
    QDBusInterface* iface() const { return iface_; }
    QString path() const;
private Q_SLOTS:
    void onWatchedSignal();
    void onServiceOwnerChanged(const QString& name, const QString& oldOwner, const QString& newOwner);
private:
    void setDaemonAvailable(bool available);
    QDBusInterface* iface_{nullptr};
    QString objectName_;
    bool daemonAvailable_{false};
};
}
