#include "pane/settings/DisplaySettingsClient.hpp"

#include <QDBusConnection>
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
			emit outputsChanged();
			emit selectedOutputChanged();
			emit outputInfoChanged();
			emit modesChanged();
			emit primaryChanged();
			emit allInfosChanged();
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

void DisplaySettingsClient::onDaemonChanged() {
	refresh();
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
