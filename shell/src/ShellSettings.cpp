#include "pane/shell/ShellSettings.hpp"
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QTimer>
namespace pane::shell {
namespace {
constexpr const char* serviceName = "org.pane.Settings";
constexpr const char* objectPath = "/org/pane/Settings/Shell";
constexpr const char* interfaceName = "org.pane.Settings.Shell";
bool isValidPosition(const QString& position) {
    return position == QStringLiteral("top") || position == QStringLiteral("bottom");
}
bool isValidMonitors(const QString& monitors) {
    return monitors == QStringLiteral("all") || monitors == QStringLiteral("primary");
}
bool isValidColorScheme(const QString& scheme) {
    return scheme == QStringLiteral("dark") || scheme == QStringLiteral("light");
}
bool isValidMainColor(const QString& color) {
    return color == QStringLiteral("purple") || color == QStringLiteral("blue");
}
}
ShellSettings::ShellSettings(QObject* parent) : QObject{parent} {
    iface_ = new QDBusInterface{QString::fromLatin1(serviceName),
        QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
        QDBusConnection::sessionBus(), this};
    QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
        QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
        QStringLiteral("BarPositionChanged"), this, SLOT(onDaemonChanged()));
    QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
        QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
        QStringLiteral("BarMonitorsChanged"), this, SLOT(onDaemonChanged()));
    QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
        QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
        QStringLiteral("ColorSchemeChanged"), this, SLOT(onDaemonChanged()));
    QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
        QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
        QStringLiteral("MainColorChanged"), this, SLOT(onDaemonChanged()));
    connect(QDBusConnection::sessionBus().interface(),
        &QDBusConnectionInterface::serviceOwnerChanged, this,
        &ShellSettings::onServiceOwnerChanged);
    refresh();
    // The daemon normally answers within milliseconds; still missing after
    // this grace period means the settings plane is down, which must be
    // loud because the shell cannot show bars without it.
    QTimer::singleShot(10000, this, [this] {
        if (!available_)
            qCritical("Settings daemon (org.pane.Settings.Shell) unreachable; shell bars disabled until it answers");
    });
}
void ShellSettings::refresh() {
    const bool answered = queryDaemon();
    if (answered) queryColorScheme();
    setAvailable(answered);
}
// Kept apart from the bar values: colours the daemon cannot give leave
// the previous colours, they do not take the bars away.
void ShellSettings::queryColorScheme() {
    const QDBusReply<QString> scheme = iface_->call(QStringLiteral("GetColorScheme"));
    if (!scheme.isValid() || !isValidColorScheme(scheme.value())) {
        qWarning("Settings daemon gave no valid colour scheme; keeping previous");
    } else if (colorScheme_ != scheme.value()) {
        colorScheme_ = scheme.value();
        Q_EMIT colorSchemeChanged();
    }
    const QDBusReply<QString> color = iface_->call(QStringLiteral("GetMainColor"));
    if (!color.isValid() || !isValidMainColor(color.value())) {
        qWarning("Settings daemon gave no valid main colour; keeping previous");
    } else if (mainColor_ != color.value()) {
        mainColor_ = color.value();
        Q_EMIT mainColorChanged();
    }
}
void ShellSettings::onDaemonChanged() {
    refresh();
}
void ShellSettings::onServiceOwnerChanged(const QString& name, const QString&, const QString&) {
    if (name == QString::fromLatin1(serviceName)) refresh();
}
bool ShellSettings::queryDaemon() {
    const QDBusReply<QString> position = iface_->call(QStringLiteral("GetBarPosition"));
    const QDBusReply<QString> monitors = iface_->call(QStringLiteral("GetBarMonitors"));
    if (!position.isValid() || !monitors.isValid()) return false;
    if (!isValidPosition(position.value()) || !isValidMonitors(monitors.value())) {
        qWarning("Settings daemon returned invalid shell values; keeping previous");
        return true;
    }
    if (barPosition_ != position.value()) {
        barPosition_ = position.value();
        Q_EMIT barPositionChanged();
    }
    if (barMonitors_ != monitors.value()) {
        barMonitors_ = monitors.value();
        Q_EMIT barMonitorsChanged();
    }
    return true;
}
void ShellSettings::setAvailable(bool available) {
    if (available_ == available) return;
    available_ = available;
    Q_EMIT availableChanged();
}
}
