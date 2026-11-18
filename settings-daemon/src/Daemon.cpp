#include "pane/daemon/Daemon.hpp"

#include "pane/daemon/CompositorClient.hpp"
#include "pane/daemon/DisplayService.hpp"
#include "pane/daemon/SensorMonitor.hpp"
#include "pane/daemon/SettingsStore.hpp"

#include <QDBusConnection>
#include <QDebug>

namespace pane::daemon {
namespace {

constexpr const char* serviceName = "org.pane.Settings";
constexpr const char* objectPath = "/org/pane/Settings/Display";
constexpr const char* autoRotateKey = "auto_rotate";
constexpr const char* transformKey = "transform";

} // namespace

Daemon::Daemon(QObject* parent) : QObject{parent} {
	store_ = new SettingsStore{SettingsStore::defaultFilePath(), this};
	client_ = new CompositorClient{this};
	sensor_ = new SensorMonitor{this};
	service_ = new DisplayService{client_, store_, sensor_, this};
}

bool Daemon::start() {
	if (!store_->load()) {
		qWarning() << "Stored settings unreadable, starting fresh";
	}
	QDBusConnection bus = QDBusConnection::sessionBus();
	if (!bus.registerService(QString::fromLatin1(serviceName))) {
		qCritical() << "Failed to own" << serviceName;
		return false;
	}
	if (!bus.registerObject(QString::fromLatin1(objectPath), service_,
			QDBusConnection::ExportAllSlots |
				QDBusConnection::ExportAllSignals)) {
		qCritical() << "Failed to export" << objectPath;
		return false;
	}
	connect(client_, &CompositorClient::outputsChanged, service_,
		&DisplayService::OutputsChanged);
	connect(client_, &CompositorClient::outputChanged, service_,
		&DisplayService::OutputChanged);
	connect(client_, &CompositorClient::outputsChanged, this,
		&Daemon::applyStoredConfigs);
	connect(sensor_, &SensorMonitor::orientationChanged, this,
		&Daemon::applyOrientation);
	if (!client_->waitForCompositor(10000)) {
		qWarning() << "Compositor display API not found, running idle";
	} else {
		applyStoredConfigs();
	}
	if (!sensor_->start()) {
		qInfo() << "Continuing without the orientation sensor";
	}
	return true;
}

void Daemon::applyStoredConfigs() {
	const QStringList connected = client_->outputs();
	for (const QString& name : connected) {
		const QVariantMap stored = store_->outputConfig(name);
		if (stored.isEmpty()) {
			continue;
		}
		QVariantMap hardware = stored;
		hardware.remove(QString::fromLatin1(autoRotateKey));
		const bool autoOn =
			stored.value(QString::fromLatin1(autoRotateKey), false).toBool();
		if (autoOn) {
			hardware.remove(QString::fromLatin1(transformKey));
		}
		if (!hardware.isEmpty()) {
			client_->applyOutput(name, hardware);
		}
		if (autoOn) {
			if (const std::optional<unsigned> transform =
					sensor_->currentTransform()) {
				QVariantMap rotation;
				rotation.insert(QString::fromLatin1(transformKey), *transform);
				client_->applyOutput(name, rotation);
			}
		}
	}
	const QString primary = store_->primary();
	if (!primary.isEmpty() && connected.contains(primary)) {
		client_->setPrimary(primary);
	}
}

void Daemon::applyOrientation(unsigned transform) {
	const QStringList connected = client_->outputs();
	for (const QString& name : store_->autoRotateOutputs()) {
		if (!connected.contains(name)) {
			continue;
		}
		QVariantMap rotation;
		rotation.insert(QString::fromLatin1(transformKey), transform);
		client_->applyOutput(name, rotation);
	}
}

} // namespace pane::daemon
