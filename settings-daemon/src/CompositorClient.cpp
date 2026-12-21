// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/CompositorClient.hpp"
#include "pane/daemon/CompositorConfigKeys.hpp"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDebug>
#include <QThread>

namespace pane::daemon {
namespace {

constexpr const char* serviceName = "org.pane.Compositor";
constexpr const char* objectPath = "/org/pane/Compositor/Display";
constexpr const char* interfaceName = "org.pane.Compositor.Display";

} // namespace

CompositorClient::CompositorClient(QObject* parent) : QObject{parent} {}

void CompositorClient::subscribe() {
	if (!iface_) {
		iface_ = new QDBusInterface{QString::fromLatin1(serviceName),
			QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
			QDBusConnection::sessionBus(), this};
	}
	qInfo() << "Startup: subscribing OutputsChanged";
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("OutputsChanged"), this, SIGNAL(outputsChanged()));
	qInfo() << "Startup: subscribed OutputsChanged";
	qInfo() << "Startup: subscribing OutputChanged";
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("OutputChanged"), this,
		SIGNAL(outputChanged(QString)));
	qInfo() << "Startup: subscribed OutputChanged";
	qInfo() << "Startup: subscribing TouchDevicesChanged";
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("TouchDevicesChanged"), this,
		SIGNAL(touchDevicesChanged()));
	qInfo() << "Startup: subscribed TouchDevicesChanged";
	qInfo() << "Startup: subscribing XwaylandScaleAppsChanged";
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("XwaylandScaleAppsChanged"), this,
		SIGNAL(xwaylandScaleAppsChanged()));
	qInfo() << "Startup: subscribed XwaylandScaleAppsChanged";
}

bool CompositorClient::waitForCompositor(int timeoutMs) {
	QDBusConnectionInterface* bus = QDBusConnection::sessionBus().interface();
	int waited = 0;
	while (waited < timeoutMs) {
		if (bus && bus->isServiceRegistered(QString::fromLatin1(serviceName))) {
			return true;
		}
		QThread::msleep(50);
		waited += 50;
	}
	return bus && bus->isServiceRegistered(QString::fromLatin1(serviceName));
}

QStringList CompositorClient::outputs() {
	const QDBusReply<QStringList> reply = iface_->call(QStringLiteral("GetOutputs"));
	if (!reply.isValid()) {
		qWarning() << "GetOutputs failed:" << reply.error().message();
		return {};
	}
	return reply.value();
}

QVariantMap CompositorClient::outputInfo(const QString& name, bool* ok) {
	const QDBusReply<QVariantMap> reply =
		iface_->call(QStringLiteral("GetOutput"), name);
	if (!reply.isValid()) {
		qWarning() << "GetOutput failed:" << reply.error().message();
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

QList<QVariantMap> CompositorClient::modes(const QString& name, bool* ok) {
	const QDBusReply<QList<QVariantMap>> reply =
		iface_->call(QStringLiteral("GetModes"), name);
	if (!reply.isValid()) {
		qWarning() << "GetModes failed:" << reply.error().message();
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

bool CompositorClient::applyOutput(const QString& name, const QVariantMap& config) {
	// Every path that sends a config to the compositor passes through here,
	// so the daemon's own keys are removed in this one place.
	QStringList dropped;
	const QVariantMap compositorConfig =
		CompositorConfigKeys::filter(config, &dropped);
	if (!dropped.isEmpty()) {
		qDebug() << "ApplyOutput" << name << "not sending daemon keys" << dropped;
	}
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("ApplyOutput"), name, compositorConfig);
	if (!reply.isValid()) {
		qWarning() << "ApplyOutput failed:" << reply.error().message();
		return false;
	}
	return reply.value();
}

bool CompositorClient::setPrimary(const QString& name) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetPrimary"), name);
	if (!reply.isValid()) {
		qWarning() << "SetPrimary failed:" << reply.error().message();
		return false;
	}
	return reply.value();
}

QString CompositorClient::primary() {
	const QDBusReply<QString> reply = iface_->call(QStringLiteral("GetPrimary"));
	if (!reply.isValid()) {
		qWarning() << "GetPrimary failed:" << reply.error().message();
		return {};
	}
	return reply.value();
}

QList<QVariantMap> CompositorClient::touchDevices(bool* ok) {
	const QDBusReply<QList<QVariantMap>> reply =
		iface_->call(QStringLiteral("GetTouchDevices"));
	if (!reply.isValid()) {
		qWarning() << "GetTouchDevices failed:" << reply.error().message();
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

QStringList CompositorClient::outputTouch(const QString& name, bool* ok) {
	const QDBusReply<QStringList> reply =
		iface_->call(QStringLiteral("GetOutputTouch"), name);
	if (!reply.isValid()) {
		qWarning() << "GetOutputTouch failed:" << reply.error().message();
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

bool CompositorClient::setOutputTouch(
	const QString& name, const QStringList& touches) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetOutputTouch"), name, touches);
	if (!reply.isValid()) {
		qWarning() << "SetOutputTouch failed:" << reply.error().message();
		return false;
	}
	return reply.value();
}

bool CompositorClient::xwaylandScaleApps(bool* ok) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("GetXwaylandScaleApps"));
	if (!reply.isValid()) {
		qWarning() << "GetXwaylandScaleApps failed:" << reply.error().message();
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

bool CompositorClient::setXwaylandScaleApps(bool enabled) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetXwaylandScaleApps"), enabled);
	if (!reply.isValid()) {
		qWarning() << "SetXwaylandScaleApps failed:" << reply.error().message();
		return false;
	}
	return reply.value();
}

} // namespace pane::daemon
