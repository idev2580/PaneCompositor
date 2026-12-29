// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/TrayItem.hpp"
#include <QBuffer>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QIcon>
#include <QtEndian>

namespace pane::shell {
namespace {
const QString sni = "org.kde.StatusNotifierItem";
const QString properties = "org.freedesktop.DBus.Properties";
const QString menu = "com.canonical.dbusmenu";

QString iconSource(const QVariantMap& data, const QString& prefix) {
    const auto name = data.value(prefix + "IconName").toString();
    const auto theme = data.value("IconThemePath").toString();
    QIcon icon;
    if (!name.isEmpty()) {
        if (QDir::isAbsolutePath(name)) icon = QIcon(name);
        else if (!theme.isEmpty()) icon = QIcon(QDir(theme).filePath(name + ".png"));
        if (icon.isNull()) icon = QIcon::fromTheme(name);
    }
    QImage image = icon.pixmap(48).toImage();
    const auto pixels = data.value(prefix + "IconPixmap").value<QDBusArgument>();
    if (image.isNull() && pixels.currentSignature() == "a(iiay)") {
        pixels.beginArray();
        while (!pixels.atEnd()) {
            int w, h;
            QByteArray bytes;
            pixels.beginStructure();
            pixels >> w >> h >> bytes;
            pixels.endStructure();
            if (w <= 0 || h <= 0 || w > 1024 || h > 1024 || bytes.size() != w*h*4) continue;
            if (!image.isNull() && qAbs(w - 48) >= qAbs(image.width() - 48)) continue;
            image = QImage(w, h, QImage::Format_ARGB32);
            qFromBigEndian<quint32>(bytes.constData(), w*h, image.bits());
        }
        pixels.endArray();
    }
    if (image.isNull()) return {};
    QBuffer png;
    png.open(QIODevice::WriteOnly);
    image.scaled(48, 48, Qt::KeepAspectRatio, Qt::SmoothTransformation).save(&png, "PNG");
    return "data:image/png;base64," + QString::fromLatin1(png.data().toBase64());
}

QVariantList menuChildren(const QDBusArgument& root) {
    int parent;
    QVariantMap props;
    QVariantList result;
    if (root.currentSignature() != "(ia{sv}av)") return result;
    root.beginStructure();
    root >> parent >> props;
    root.beginArray();
    while (!root.atEnd()) {
        QDBusVariant variant;
        root >> variant;
        const auto child = variant.variant().value<QDBusArgument>();
        if (child.currentSignature() != "(ia{sv}av)") continue;
        int id;
        QVariantList nested;
        props.clear();
        child.beginStructure();
        child >> id >> props >> nested;
        child.endStructure();
        if (!props.value("visible", true).toBool()) continue;
        auto label = props.value("label").toString();
        label.replace("__", "\x1f").remove('_').replace('\x1f', '_');
        result.append(QVariantMap{{"id", id}, {"parentId", parent}, {"label", label},
            {"enabled", props.value("enabled", true)}, {"checked", props.value("toggle-state").toInt() == 1},
            {"separator", props.value("type") == "separator"},
            {"submenu", props.value("children-display") == "submenu" || !nested.isEmpty()}});
    }
    root.endArray();
    root.endStructure();
    return result;
}
}

TrayItem::TrayItem(const QString& serviceName, const QString& objectPath, QObject* parent)
    : QObject(parent), service(serviceName), path(objectPath) {
    auto bus = QDBusConnection::sessionBus();
    for (auto signal : {"NewIcon", "NewAttentionIcon", "NewStatus", "NewTitle", "NewMenu"})
        bus.connect(service, path, sni, signal, this, SLOT(refresh()));
    bus.connect(service, path, properties, "PropertiesChanged", this, SLOT(refresh()));
    refresh();
}

void TrayItem::refresh() {
    auto bus = QDBusConnection::sessionBus();
    auto get = QDBusMessage::createMethodCall(service, path, properties, "GetAll");
    auto* call = new QDBusPendingCallWatcher(bus.asyncCall(get << sni, 3000), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call, request = ++revision] {
        call->deleteLater();
        QDBusPendingReply<QVariantMap> reply = *call;
        if (request != revision || reply.isError()) return;
        const auto data = reply.value();
        const auto status = data.value("Status").toString();
        title = data.value("Title").toString();
        if (title.isEmpty()) title = data.value("Id", service).toString();
        icon = status == "NeedsAttention" ? iconSource(data, "Attention") : QString();
        if (icon.isEmpty()) icon = iconSource(data, "");
        menuOnly = data.value("ItemIsMenu").toBool();
        const auto next = data.value("Menu").value<QDBusObjectPath>().path();
        if (menuPath != next) {
            auto connection = QDBusConnection::sessionBus();
            if (hasMenu()) connection.disconnect(service, menuPath, menu, {}, this, SLOT(reload()));
            if (parentId >= 0) Q_EMIT menuFailed();
            menuPath = next;
            if (hasMenu())
                for (auto signal : {"LayoutUpdated", "ItemsPropertiesUpdated"})
                    connection.connect(service, menuPath, menu, signal, this, SLOT(reload()));
        }
        Q_EMIT changed();
        if (visible != (status != "Passive")) {
            visible = status != "Passive";
            if (!visible) Q_EMIT removed();
            Q_EMIT visibilityChanged();
        }
    });
}

void TrayItem::invoke(const QString& action, int x, int y) {
    auto msg = QDBusMessage::createMethodCall(service, path, sni, action);
    QDBusConnection::sessionBus().asyncCall(msg << x << y);
}

void TrayItem::closeMenu() {
    ++menuRevision;
    parentId = -1;
    entries.clear();
    Q_EMIT menuChanged();
}

void TrayItem::loadMenu(int id) {
    closeMenu();
    parentId = id;
    auto msg = QDBusMessage::createMethodCall(service, menuPath, menu, "AboutToShow");
    auto* call = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg << id, 1500), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call, request = menuRevision] {
        call->deleteLater();
        if (request == menuRevision) readLayout(request);
    });
}

void TrayItem::reload() {
    if (parentId >= 0) readLayout(++menuRevision);
}

void TrayItem::readLayout(int request) {
    auto msg = QDBusMessage::createMethodCall(service, menuPath, menu, "GetLayout");
    msg << parentId << 1 << QStringList{};
    auto* call = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg, 3000), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call, request] {
        call->deleteLater();
        if (request != menuRevision) return;
        const auto args = call->reply().arguments();
        entries = menuChildren(args.value(1).value<QDBusArgument>());
        Q_EMIT menuChanged();
        if (entries.isEmpty()) Q_EMIT menuFailed();
    });
}

void TrayItem::trigger(int id) {
    auto msg = QDBusMessage::createMethodCall(service, menuPath, menu, "Event");
    msg << id << "clicked" << QVariant::fromValue(QDBusVariant(0)) << quint32(0);
    QDBusConnection::sessionBus().asyncCall(msg);
}
}
