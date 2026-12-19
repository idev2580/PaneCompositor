#include "pane/daemon/PowerClient.hpp"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDebug>

namespace pane::daemon {
namespace {

constexpr const char* serviceName = "org.pane.Compositor.Power";
constexpr const char* objectPath = "/org/pane/Compositor/Power";
constexpr const char* interfaceName = "org.pane.Compositor.Power";

} // namespace

PowerClient::PowerClient(QObject* parent) : QObject{parent} {
	iface_ = new QDBusInterface{QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QDBusConnection::sessionBus(), this};
}

bool PowerClient::setPowerButtonAction(const QString& action) {
	return call("SetPowerButtonAction", action);
}

bool PowerClient::setLidCloseAction(const QString& action) {
	return call("SetLidCloseAction", action);
}

bool PowerClient::call(const char* method, const QString& action) {
	const QDBusReply<bool> reply =
		iface_->call(QString::fromLatin1(method), action);
	if (!reply.isValid()) {
		qWarning() << method << "failed:" << reply.error().message();
		return false;
	}
	return reply.value();
}

} // namespace pane::daemon
