#include "pane/daemon/InputClient.hpp"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDebug>

namespace pane::daemon {
namespace {

constexpr const char* serviceName = "org.pane.Compositor.Inputs";
constexpr const char* objectPath = "/org/pane/Compositor/Inputs";
constexpr const char* interfaceName = "org.pane.Compositor.Inputs";

} // namespace

InputClient::InputClient(QObject* parent) : QObject{parent} {}

void InputClient::subscribe() {
	if (!iface_) {
		iface_ = new QDBusInterface{QString::fromLatin1(serviceName),
			QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
			QDBusConnection::sessionBus(), this};
	}
	qInfo() << "Startup: subscribing TapToClickChanged";
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("TapToClickChanged"), this,
		SIGNAL(tapToClickChanged()));
	qInfo() << "Startup: subscribed TapToClickChanged";
}

bool InputClient::tapToClick(bool* ok) {
	const QDBusReply<bool> reply = iface_->call(QStringLiteral("GetTapToClick"));
	if (!reply.isValid()) {
		qWarning() << "GetTapToClick failed:" << reply.error().message();
		if (ok) {
			*ok = false;
		}
		return true;
	}
	if (ok) {
		*ok = true;
	}
	return reply.value();
}

bool InputClient::setTapToClick(bool enabled) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetTapToClick"), enabled);
	if (!reply.isValid()) {
		qWarning() << "SetTapToClick failed:" << reply.error().message();
		return false;
	}
	return reply.value();
}

} // namespace pane::daemon
