// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/NotificationServer.hpp"
#include <QDBusConnectionInterface>
#include <QRegularExpression>
#include <QTimer>

namespace pane::shell {
namespace {
const QString serviceName = QStringLiteral("org.freedesktop.Notifications");
const QString objectPath = QStringLiteral("/org/freedesktop/Notifications");
// "urgency" hint value for critical notifications, which must not expire.
constexpr int criticalUrgency = 2;
}

// The server offers no body-markup, so markup a sender puts in the body
// anyway is filtered out, as the specification's Markup section asks:
// <br> and </p> become line breaks, other tags are dropped, and character
// references (&lt; &gt; &quot; &apos; &amp; &#N; &#xN;) become their
// characters. A "<" that does not start a tag (e.g. "a < b") is kept, as
// Plasma's sanitize keeps it. The result is trimmed either way.
QString NotificationServer::plainBody(const QString& body) {
    QString text = body;
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    if (text.contains(u'<') || text.contains(u'&')) {
        static const QRegularExpression lineBreak{QStringLiteral("<br\\b[^>]*>\\s*|</p\\s*>\\s*"),
            QRegularExpression::CaseInsensitiveOption};
        static const QRegularExpression tag{QStringLiteral("<(?=[/a-zA-Z!?])[^>]*>")};
        static const QRegularExpression numeric{QStringLiteral("&#(?:([0-9]+)|[xX]([0-9a-fA-F]+));")};
        text.replace(lineBreak, QStringLiteral("\n"));
        text.remove(tag);
        text.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
        text.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
        text.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
        text.replace(QStringLiteral("&apos;"), QStringLiteral("'"));
        QString decoded;
        qsizetype last = 0;
        auto matches = numeric.globalMatch(text);
        while (matches.hasNext()) {
            const auto match = matches.next();
            bool ok = false;
            const uint code = match.capturedLength(1) > 0 ? match.captured(1).toUInt(&ok, 10)
                                                         : match.captured(2).toUInt(&ok, 16);
            decoded += QStringView{text}.mid(last, match.capturedStart() - last);
            if (ok && code > 0 && code <= 0x10FFFF && (code < 0xD800 || code > 0xDFFF)) {
                const char32_t character = code;
                decoded += QString::fromUcs4(&character, 1);
            } else {
                decoded += match.captured();
            }
            last = match.capturedEnd();
        }
        decoded += QStringView{text}.mid(last);
        text = decoded;
        text.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    }
    return text.trimmed();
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
    // persistence: notifications are kept until the user or the sender
    // closes them. body: the panel's list shows it, as plain text (no
    // body-markup). No icons or actions are shown.
    return {QStringLiteral("body"), QStringLiteral("persistence")};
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
    Q_UNUSED(app_icon)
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
    entry.appName = app_name;
    entry.summary = summary;
    entry.body = plainBody(body);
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
    refreshList();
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
    refreshList();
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
    if (!notify) return;
    refreshList();
    Q_EMIT countChanged();
}

void NotificationServer::dismiss(uint id) {
    if (!notifications_.contains(id)) return;
    remove(id);
    Q_EMIT NotificationClosed(id, Dismissed);
}

void NotificationServer::dismissAll() {
    if (order_.isEmpty()) return;
    const QList<uint> all = order_;
    for (const uint id : all) remove(id, false);
    refreshList();
    Q_EMIT countChanged();
    for (const uint id : all) Q_EMIT NotificationClosed(id, Dismissed);
}

void NotificationServer::refreshList() {
    QVariantList rows;
    rows.reserve(order_.size());
    for (auto it = order_.crbegin(); it != order_.crend(); ++it) {
        const Entry entry = notifications_.value(*it);
        rows.append(QVariantMap{{QStringLiteral("id"), *it},
            {QStringLiteral("appName"), entry.appName},
            {QStringLiteral("summary"), entry.summary},
            {QStringLiteral("body"), entry.body}});
    }
    list_.setRows(rows);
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
