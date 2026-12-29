// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QDBusContext>
#include <QDBusServiceWatcher>
#include <QMap>
#include <QVariant>

namespace pane::shell {
class TrayItem;
class TrayWatcher final : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.StatusNotifierWatcher")
    Q_PROPERTY(QStringList RegisteredStatusNotifierItems READ registered NOTIFY itemsChanged SCRIPTABLE true)
    Q_PROPERTY(bool IsStatusNotifierHostRegistered READ active CONSTANT SCRIPTABLE true)
    Q_PROPERTY(int ProtocolVersion READ version CONSTANT SCRIPTABLE true)
public:
    TrayWatcher();
    QStringList registered() const { return entries.keys(); }
    bool active() const { return true; }
    int version() const { return 0; }
    Q_INVOKABLE QVariantList items() const;
public Q_SLOTS:
    void RegisterStatusNotifierItem(const QString& service);
    void RegisterStatusNotifierHost(const QString&);
Q_SIGNALS:
    void StatusNotifierItemRegistered(const QString& id);
    void StatusNotifierItemUnregistered(const QString& id);
    void StatusNotifierHostRegistered();
    void itemsChanged();
private Q_SLOTS:
    void add(const QString& id);
    void remove(const QString& id);
    void start();
private:
    QDBusServiceWatcher services;
    QMap<QString, TrayItem*> entries;
    bool owner = false;
    int generation = 0;
};
}
