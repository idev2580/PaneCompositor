// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include "pane/shell/KeyedListModel.hpp"
#include <QDBusConnection>
#include <QDBusContext>
#include <QHash>
#include <QList>
#include <QObject>
#include <QStringList>
#include <QVariantMap>

class QTimer;

namespace pane::shell {
// The session's notification server: owns org.freedesktop.Notifications
// and implements the Desktop Notifications Specification 1.2 interface at
// /org/freedesktop/Notifications. Received notifications are kept the way
// Plasma's libnotificationmanager keeps them, and count is their number,
// shown by the top bar. list holds them newest first for the notification
// list in the quick controls panel: rows {id, appName, summary, body}
// (docs/design/Notifications.md).
class NotificationServer final : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Notifications")
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QObject* list READ list CONSTANT)
public:
    // NotificationClosed reasons from the specification.
    enum CloseReason : uint { Expired = 1, Dismissed = 2, Closed = 3, Undefined = 4 };
    // Timeout used when Notify asks for the server's default (-1): Plasma's
    // default PopupTimeout.
    static constexpr int defaultTimeoutMs = 5000;
    // Most notifications held, as in Plasma (s_notificationsLimit); at the
    // limit the oldest half is discarded.
    static constexpr qsizetype maxNotifications = 1000;

    explicit NotificationServer(QObject* parent = nullptr);
    // Exports the object, then asks for the name. Returns false and logs a
    // warning when either fails, e.g. another notification server runs.
    bool start(QDBusConnection bus);
    int count() const { return static_cast<int>(notifications_.size()); }
    QObject* list() { return &list_; }
    // Body text with markup removed (the server offers no body-markup).
    static QString plainBody(const QString& body);
    // The user closed one notification, or all of them, from the panel:
    // NotificationClosed with reason 2 (dismissed by the user).
    Q_INVOKABLE void dismiss(uint id);
    Q_INVOKABLE void dismissAll();

public Q_SLOTS:
    Q_SCRIPTABLE QStringList GetCapabilities() const;
    Q_SCRIPTABLE uint Notify(const QString& app_name, uint replaces_id,
        const QString& app_icon, const QString& summary, const QString& body,
        const QStringList& actions, const QVariantMap& hints, int expire_timeout);
    Q_SCRIPTABLE void CloseNotification(uint id);
    Q_SCRIPTABLE QString GetServerInformation(QString& vendor, QString& version,
        QString& spec_version) const;

Q_SIGNALS:
    Q_SCRIPTABLE void NotificationClosed(uint id, uint reason);
    void countChanged();

private:
    struct Entry {
        QString appName;
        QString summary;
        QString body;
        // Transient notifications by-pass persistence: they are removed
        // when they expire instead of staying in the count.
        bool transient{false};
        // Expired notifications stay (persistence) after NotificationClosed.
        bool expired{false};
        QTimer* timer{nullptr};
    };
    uint nextId();
    void expire(uint id);
    // notify: emit countChanged (false while removing many at once).
    void remove(uint id, bool notify = true);
    void discardOldest();
    void refreshList();
    void discardTimer(Entry& entry);

    QHash<uint, Entry> notifications_;
    // Held IDs, oldest first.
    QList<uint> order_;
    KeyedListModel list_{QStringLiteral("id")};
    uint lastId_{0};
};
} // namespace pane::shell
