// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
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
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("TouchpadNaturalScrollChanged"), this,
		SIGNAL(touchpadNaturalScrollChanged()));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("MouseNaturalScrollChanged"), this,
		SIGNAL(mouseNaturalScrollChanged()));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("VirtualKeyboardChanged"), this,
		SIGNAL(virtualKeyboardChanged()));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("OskModeChanged"), this, SIGNAL(oskModeChanged()));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("HasPhysicalKeyboardChanged"), this,
		SIGNAL(hasPhysicalKeyboardChanged(bool)));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("KeyRemapsChanged"), this, SIGNAL(keyRemapsChanged()));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("MediaKey"), this, SIGNAL(mediaKeyPressed(QString)));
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

bool InputClient::touchpadNaturalScroll(bool* ok) {
	const QDBusReply<bool> reply = iface_->call(QStringLiteral("GetTouchpadNaturalScroll"));
	if (!reply.isValid()) {
		qWarning() << "GetTouchpadNaturalScroll failed:" << reply.error().message();
		if (ok) {
			*ok = false;
		}
		return false;
	}
	if (ok) {
		*ok = true;
	}
	return reply.value();
}

bool InputClient::setTouchpadNaturalScroll(bool enabled) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetTouchpadNaturalScroll"), enabled);
	if (!reply.isValid()) {
		qWarning() << "SetTouchpadNaturalScroll failed:" << reply.error().message();
		return false;
	}
	return reply.value();
}

bool InputClient::mouseNaturalScroll(bool* ok) {
	const QDBusReply<bool> reply = iface_->call(QStringLiteral("GetMouseNaturalScroll"));
	if (!reply.isValid()) {
		qWarning() << "GetMouseNaturalScroll failed:" << reply.error().message();
		if (ok) {
			*ok = false;
		}
		return false;
	}
	if (ok) {
		*ok = true;
	}
	return reply.value();
}

bool InputClient::setMouseNaturalScroll(bool enabled) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetMouseNaturalScroll"), enabled);
	if (!reply.isValid()) {
		qWarning() << "SetMouseNaturalScroll failed:" << reply.error().message();
		return false;
	}
	return reply.value();
}

QString InputClient::virtualKeyboard(bool* ok) {
	const QDBusReply<QString> reply =
		iface_->call(QStringLiteral("GetVirtualKeyboard"));
	if (!reply.isValid()) {
		qWarning() << "GetVirtualKeyboard failed:" << reply.error().message();
		if (ok) {
			*ok = false;
		}
		return {};
	}
	if (ok) {
		*ok = true;
	}
	return reply.value();
}

bool InputClient::setVirtualKeyboard(const QString& desktopPath) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetVirtualKeyboard"), desktopPath);
	if (!reply.isValid()) {
		qWarning() << "SetVirtualKeyboard failed:" << reply.error().message();
		return false;
	}
	return reply.value();
}

QString InputClient::oskMode(bool* ok) {
	const QDBusReply<QString> reply = iface_->call(QStringLiteral("GetOskMode"));
	if (!reply.isValid()) {
		qWarning() << "GetOskMode failed:" << reply.error().message();
		if (ok) {
			*ok = false;
		}
		return QStringLiteral("auto");
	}
	if (ok) {
		*ok = true;
	}
	return reply.value();
}

bool InputClient::setOskMode(const QString& mode) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetOskMode"), mode);
	if (!reply.isValid()) {
		qWarning() << "SetOskMode failed:" << reply.error().message();
		return false;
	}
	return reply.value();
}

bool InputClient::hasPhysicalKeyboard(bool* ok) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("GetHasPhysicalKeyboard"));
	if (!reply.isValid()) {
		qWarning() << "GetHasPhysicalKeyboard failed:"
				   << reply.error().message();
		if (ok) {
			*ok = false;
		}
		return false;
	}
	if (ok) {
		*ok = true;
	}
	return reply.value();
}

QVariantMap InputClient::keyRemaps(bool* ok) {
	const QDBusReply<QVariantMap> reply =
		iface_->call(QStringLiteral("GetKeyRemaps"));
	if (!reply.isValid()) {
		qWarning() << "GetKeyRemaps failed:" << reply.error().message();
		if (ok) {
			*ok = false;
		}
		return {};
	}
	if (ok) {
		*ok = true;
	}
	return reply.value();
}

bool InputClient::setKeyRemaps(const QVariantMap& remaps) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetKeyRemaps"), remaps);
	if (!reply.isValid()) {
		qWarning() << "SetKeyRemaps failed:" << reply.error().message();
		return false;
	}
	return reply.value();
}

} // namespace pane::daemon
