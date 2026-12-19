#include "pane/shell/NotificationServer.hpp"
#include <QDBusConnectionInterface>
#include <QTimer>

namespace pane::shell {
namespace {
const QString serviceName = QStringLiteral("org.freedesktop.Notifications");
const QString objectPath = QStringLiteral("/org/freedesktop/Notifications");
// "urgency" hint value for critical notifications, which must not expire.
constexpr int criticalUrgency = 2;
}

NotificationServer::NotificationServer(QObject* parent) : QObject{parent} {}

bool NotificationServer::start(QDBusConnection bus) {
    if (!bus.isConnected()) {
        qWarning("Notification server: no session bus.");
        return false;
    }
    if (!bus.registerObject(objectPath, this,
            QDBusConnection::ExportScriptableSlots | QDBusConnection::ExportScriptableSignals)) {
        qWarning("Notification server: failed to export %s.", qPrintable(objectPath));
        return false;
    }
    // The shell is the session's notification server, as plasmashell is in
    // Plasma: take the name from a server that allows it (e.g. one started
    // by D-Bus activation before the shell) and do not give it away later.
    const auto reply = bus.interface()->registerService(serviceName,
        QDBusConnectionInterface::ReplaceExistingService, QDBusConnectionInterface::DontAllowReplacement);
    if (!reply.isValid() || reply.value() != QDBusConnectionInterface::ServiceRegistered) {
        qWarning("Notification server: %s is owned by another program that does not give it up; "
                 "not counting notifications.", qPrintable(serviceName));
        bus.unregisterObject(objectPath);
        return false;
    }
    qInfo("Notification server: owns %s.", qPrintable(serviceName));
    return true;
}

QStringList NotificationServer::GetCapabilities() const {
    // Only persistence: notifications are kept until the sender closes them.
    // Nothing is displayed but the count, so no body, icon or action support.
    return {QStringLiteral("persistence")};
}

QString NotificationServer::GetServerInformation(QString& vendor, QString& version,
    QString& spec_version) const {
    vendor = QStringLiteral("Pane");
    version = QStringLiteral(PANE_SHELL_VERSION);
    spec_version = QStringLiteral("1.2");
    return QStringLiteral("Pane Shell");
}

uint NotificationServer::nextId() {
    // IDs are never 0 and never reuse one still held (after a wrap).
    do {
        ++lastId_;
    } while (lastId_ == 0 || notifications_.contains(lastId_));
    return lastId_;
}

uint NotificationServer::Notify(const QString& app_name, uint replaces_id,
    const QString& app_icon, const QString& summary, const QString& body,
    const QStringList& actions, const QVariantMap& hints, int expire_timeout) {
    Q_UNUSED(app_name)
    Q_UNUSED(app_icon)
    Q_UNUSED(summary)
    Q_UNUSED(body)
    Q_UNUSED(actions)
    // A replaces_id that is not held is used as the new ID, as the
    // specification says the returned value is replaces_id.
    const uint id = replaces_id != 0 ? replaces_id : nextId();
    const bool added = !notifications_.contains(id);
    if (added) {
        discardOldest();
        order_.append(id);
    }
    Entry& entry = notifications_[id];
    entry.transient = hints.value(QStringLiteral("transient")).toBool();
    bool urgencyOk = false;
    const int urgency = hints.value(QStringLiteral("urgency")).toInt(&urgencyOk);
    int timeout = expire_timeout < 0 ? defaultTimeoutMs : expire_timeout;
    if (urgencyOk && urgency == criticalUrgency) timeout = 0;
    // As in Plasma (onNotificationReplaced), a replacement gets a new
    // timeout even when the old notification already expired.
    if (timeout == 0) {
        discardTimer(entry);
    } else {
        if (!entry.timer) {
            entry.timer = new QTimer{this};
            entry.timer->setSingleShot(true);
            connect(entry.timer, &QTimer::timeout, this, [this, id] { expire(id); });
        }
        entry.timer->start(timeout);
    }
    if (added) Q_EMIT countChanged();
    return id;
}

void NotificationServer::CloseNotification(uint id) {
    // Like Plasma (Server::closeNotification), NotificationClosed is sent
    // even for an ID that is not held.
    if (notifications_.contains(id)) remove(id);
    Q_EMIT NotificationClosed(id, Closed);
}

void NotificationServer::discardOldest() {
    // Like Plasma's AbstractNotificationsModel: at the limit the oldest half
    // goes, and their senders are told they expired.
    if (order_.size() < maxNotifications) return;
    const QList<uint> discarded = order_.first(maxNotifications / 2);
    for (const uint id : discarded) remove(id, false);
    Q_EMIT countChanged();
    for (const uint id : discarded) Q_EMIT NotificationClosed(id, Expired);
}

void NotificationServer::expire(uint id) {
    const auto found = notifications_.find(id);
    if (found == notifications_.end()) return;
    if (found->transient) {
        remove(id);
    } else {
        found->expired = true;
        discardTimer(*found);
    }
    Q_EMIT NotificationClosed(id, Expired);
}

void NotificationServer::remove(uint id, bool notify) {
    Entry entry = notifications_.take(id);
    order_.removeOne(id);
    discardTimer(entry);
    if (notify) Q_EMIT countChanged();
}

void NotificationServer::discardTimer(Entry& entry) {
    if (!entry.timer) return;
    // Stopped so a pending timeout cannot expire a later notification with
    // the same ID; deleteLater because this can run from its own timeout.
    entry.timer->stop();
    entry.timer->disconnect(this);
    entry.timer->deleteLater();
    entry.timer = nullptr;
}
} // namespace pane::shell
