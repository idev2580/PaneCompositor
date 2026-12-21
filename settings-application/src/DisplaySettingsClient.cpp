// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/settings/DisplaySettingsClient.hpp"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>

namespace pane::settings {
namespace {

constexpr const char* serviceName = "org.pane.Settings";
constexpr const char* objectPath = "/org/pane/Settings/Display";
constexpr const char* interfaceName = "org.pane.Settings.Display";

} // namespace

DisplaySettingsClient::DisplaySettingsClient(QObject* parent)
	: QObject{parent} {
	iface_ = new QDBusInterface{QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QDBusConnection::sessionBus(), this};
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("OutputsChanged"), this, SLOT(onDaemonChanged()));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("OutputChanged"), this, SLOT(onDaemonChanged()));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("TouchDevicesChanged"), this, SLOT(onDaemonChanged()));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("XwaylandScaleAppsChanged"), this,
		SLOT(onDaemonChanged()));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("AutoHiDpiChanged"), this,
		SLOT(onDaemonChanged()));
	connect(QDBusConnection::sessionBus().interface(),
		&QDBusConnectionInterface::serviceOwnerChanged, this,
		&DisplaySettingsClient::onServiceOwnerChanged);
	refresh();
}

void DisplaySettingsClient::refresh() {
	const bool wasAvailable = available_;
	if (!queryDaemon()) {
		setAvailable(false);
		if (wasAvailable) {
			outputs_.clear();
			selected_.clear();
			info_.clear();
			modes_.clear();
			primary_.clear();
			allInfos_.clear();
			touchDevices_.clear();
			xwaylandScaleApps_ = false;
			autoHiDpi_ = true;
			emit outputsChanged();
			emit selectedOutputChanged();
			emit outputInfoChanged();
			emit modesChanged();
			emit primaryChanged();
			emit allInfosChanged();
			emit touchDevicesChanged();
			emit xwaylandScaleAppsChanged();
			emit autoHiDpiChanged();
		}
		return;
	}
	setAvailable(true);
}

void DisplaySettingsClient::selectOutput(const QString& name) {
	if (selected_ == name || !outputs_.contains(name)) {
		return;
	}
	selected_ = name;
	emit selectedOutputChanged();
	queryDaemon();
}

bool DisplaySettingsClient::applyConfig(const QVariantMap& config) {
	if (selected_.isEmpty()) {
		return false;
	}
	return applyOutput(selected_, config);
}

QVariantMap DisplaySettingsClient::toWireConfig(const QVariantMap& config) {
	QVariantMap wire = config;
	if (wire.contains(QStringLiteral("transform"))) {
		wire.insert(QStringLiteral("transform"),
			wire.value(QStringLiteral("transform")).toUInt());
	}
	return wire;
}

bool DisplaySettingsClient::applyOutput(
	const QString& name, const QVariantMap& config) {
	const QDBusReply<bool> reply = iface_->call(QStringLiteral("ApplyOutput"),
		name, toWireConfig(config));
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

bool DisplaySettingsClient::setPrimary(const QString& name) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetPrimary"), name);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

bool DisplaySettingsClient::setOutputTouch(
	const QString& name, const QStringList& touches) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetOutputTouch"), name, touches);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

bool DisplaySettingsClient::setXwaylandScaleApps(bool enabled) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetXwaylandScaleApps"), enabled);
	refresh();
	return reply.isValid() && reply.value();
}

bool DisplaySettingsClient::setAutoHiDpi(bool enabled) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetAutoHiDpi"), enabled);
	refresh();
	return reply.isValid() && reply.value();
}

void DisplaySettingsClient::onDaemonChanged() {
	refresh();
}

void DisplaySettingsClient::onServiceOwnerChanged(const QString& name,
	const QString& oldOwner, const QString& newOwner) {
	static_cast<void>(oldOwner);
	static_cast<void>(newOwner);
	if (name == QString::fromLatin1(serviceName)) {
		refresh();
	}
}

bool DisplaySettingsClient::queryDaemon() {
	const QDBusReply<QStringList> outputs =
		iface_->call(QStringLiteral("GetOutputs"));
	if (!outputs.isValid()) {
		return false;
	}
	outputs_ = outputs.value();
	emit outputsChanged();
	if (!outputs_.contains(selected_)) {
		selected_ = outputs_.value(0);
		emit selectedOutputChanged();
	}
	allInfos_.clear();
	for (const QString& name : outputs_) {
		const QDBusReply<QVariantMap> info =
			iface_->call(QStringLiteral("GetOutput"), name);
		if (info.isValid()) {
			allInfos_.append(info.value());
		}
		if (name == selected_) {
			info_ = info.isValid() ? info.value() : QVariantMap{};
		}
	}
	emit allInfosChanged();
	emit outputInfoChanged();
	const QDBusReply<QList<QVariantMap>> modes =
		selected_.isEmpty() ? QDBusReply<QList<QVariantMap>>{}
							: iface_->call(QStringLiteral("GetModes"), selected_);
	modes_.clear();
	if (modes.isValid()) {
		for (const QVariantMap& mode : modes.value()) {
			modes_.append(mode);
		}
	}
	emit modesChanged();
	const QDBusReply<QString> primary =
		iface_->call(QStringLiteral("GetPrimary"));
	primary_ = primary.isValid() ? primary.value() : QString{};
	emit primaryChanged();
	const QDBusReply<QList<QVariantMap>> touchDevices =
		iface_->call(QStringLiteral("GetTouchDevices"));
	touchDevices_.clear();
	if (touchDevices.isValid()) {
		for (const QVariantMap& device : touchDevices.value()) {
			touchDevices_.append(device);
		}
	}
	emit touchDevicesChanged();
	const QDBusReply<bool> scaleApps =
		iface_->call(QStringLiteral("GetXwaylandScaleApps"));
	xwaylandScaleApps_ = scaleApps.isValid() && scaleApps.value();
	emit xwaylandScaleAppsChanged();
	const QDBusReply<bool> autoHiDpi =
		iface_->call(QStringLiteral("GetAutoHiDpi"));
	const bool nextAutoHiDpi = autoHiDpi.isValid() ? autoHiDpi.value() : true;
	if (autoHiDpi_ != nextAutoHiDpi) {
		autoHiDpi_ = nextAutoHiDpi;
		emit autoHiDpiChanged();
	}
	return true;
}

void DisplaySettingsClient::setAvailable(bool available) {
	if (available_ == available) {
		return;
	}
	available_ = available;
	emit availableChanged();
}

} // namespace pane::settings
