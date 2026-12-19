#include "pane/polkit/ColorSchemeClient.hpp"
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
namespace pane::polkit {
namespace {
constexpr const char* serviceName = "org.pane.Settings";
constexpr const char* objectPath = "/org/pane/Settings/Shell";
constexpr const char* interfaceName = "org.pane.Settings.Shell";
}
ColorSchemeClient::ColorSchemeClient(QObject* parent) : QObject{parent} {
    iface_ = new QDBusInterface{QString::fromLatin1(serviceName),
        QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
        QDBusConnection::sessionBus(), this};
    for (const char* signal : {"ColorSchemeChanged", "MainColorChanged"}) {
        QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
            QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
            QString::fromLatin1(signal), this, SLOT(onDaemonChanged()));
    }
    if (auto* bus = QDBusConnection::sessionBus().interface()) {
        connect(bus, &QDBusConnectionInterface::serviceOwnerChanged, this,
            &ColorSchemeClient::onServiceOwnerChanged);
    }
    refresh();
}
void ColorSchemeClient::refresh() {
    const QDBusReply<QString> scheme = iface_->call(QStringLiteral("GetColorScheme"));
    if (scheme.isValid() && (scheme.value() == QStringLiteral("dark") || scheme.value() == QStringLiteral("light"))
        && scheme.value() != colorScheme_) {
        colorScheme_ = scheme.value();
        Q_EMIT colorSchemeChanged();
    }
    const QDBusReply<QString> color = iface_->call(QStringLiteral("GetMainColor"));
    if (color.isValid() && (color.value() == QStringLiteral("purple") || color.value() == QStringLiteral("blue"))
        && color.value() != mainColor_) {
        mainColor_ = color.value();
        Q_EMIT mainColorChanged();
    }
}
void ColorSchemeClient::onDaemonChanged() {
    refresh();
}
void ColorSchemeClient::onServiceOwnerChanged(const QString& name, const QString&, const QString& newOwner) {
    if (name == QString::fromLatin1(serviceName) && !newOwner.isEmpty()) refresh();
}
}
