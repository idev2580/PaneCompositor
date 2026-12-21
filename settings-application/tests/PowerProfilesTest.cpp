// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "PowerProfiles.hpp"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QtTest>

class ProfileService final : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.UPower.PowerProfiles")
    Q_PROPERTY(QString ActiveProfile READ active WRITE setActive)
    Q_PROPERTY(QList<QVariantMap> Profiles READ profiles)
public:
    QString active() const { return active_; }
    QList<QVariantMap> profiles() const {
        return {{{"Profile", "power-saver"}}, {{"Profile", "balanced"}}, {{"Profile", "performance"}}};
    }
    void setActive(const QString& value) {
        active_ = value;
        auto signal = QDBusMessage::createSignal("/org/freedesktop/UPower/PowerProfiles",
            "org.freedesktop.DBus.Properties", "PropertiesChanged");
        signal << QStringLiteral("org.freedesktop.UPower.PowerProfiles")
               << QVariantMap{{"ActiveProfile", value}} << QStringList{};
        QDBusConnection::sessionBus().send(signal);
    }
private:
    QString active_{"balanced"};
};

class PowerProfilesTest final : public QObject {
    Q_OBJECT
private slots:
    void synchronize() {
        // CTest launches this executable on a private dbus-run-session bus.
        QVERIFY(qEnvironmentVariableIsSet("PANE_PRIVATE_BUS"));
        qputenv("DBUS_SYSTEM_BUS_ADDRESS", qgetenv("DBUS_SESSION_BUS_ADDRESS"));
        qDBusRegisterMetaType<QList<QVariantMap>>();
        auto bus = QDBusConnection::sessionBus();
        ProfileService service;
        QVERIFY(bus.registerObject("/org/freedesktop/UPower/PowerProfiles",
            &service, QDBusConnection::ExportAllProperties));
        const QString name = "org.freedesktop.UPower.PowerProfiles";
        QVERIFY(bus.registerService(name));
        pane::PowerProfiles shell;
        pane::PowerProfiles settings;
        QTRY_COMPARE(shell.current(), 1);
        QTRY_COMPARE(settings.labels().size(), 3);
        settings.select(2);
        QTRY_COMPARE(shell.current(), 2);
        QTRY_VERIFY(!settings.busy());
        shell.select(0);
        QTRY_COMPARE(settings.current(), 0);
        QVERIFY(bus.unregisterService(name));
        QTRY_VERIFY(settings.labels().isEmpty());
    }
};

QTEST_GUILESS_MAIN(PowerProfilesTest)
#include "PowerProfilesTest.moc"
