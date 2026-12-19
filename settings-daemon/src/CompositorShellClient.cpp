#include "pane/daemon/CompositorShellClient.hpp"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDebug>

namespace pane::daemon {
namespace {

constexpr const char* serviceName = "org.pane.Compositor";
constexpr const char* objectPath = "/org/pane/Compositor/Shell";
constexpr const char* interfaceName = "org.pane.Compositor.Shell";

} // namespace

CompositorShellClient::CompositorShellClient(QObject* parent)
	: QObject{parent} {}

bool CompositorShellClient::setMainColor(const QString& color) {
	if (!iface_) {
		iface_ = new QDBusInterface{QString::fromLatin1(serviceName),
			QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
			QDBusConnection::sessionBus(), this};
	}
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetMainColor"), color);
	if (!reply.isValid()) {
		qWarning() << "SetMainColor failed:" << reply.error().message();
		return false;
	}
	return reply.value();
}

} // namespace pane::daemon
