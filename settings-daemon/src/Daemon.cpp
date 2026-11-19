#include "pane/daemon/Daemon.hpp"

#include "pane/daemon/CompositorClient.hpp"
#include "pane/daemon/DisplayService.hpp"
#include "pane/daemon/InputClient.hpp"
#include "pane/daemon/InputService.hpp"
#include "pane/daemon/MonitorId.hpp"
#include "pane/daemon/RotationOffset.hpp"
#include "pane/daemon/SensorMonitor.hpp"
#include "pane/daemon/SettingsStore.hpp"
#include "pane/daemon/TouchRestore.hpp"

#include <QDBusConnection>
#include <QDebug>
#include <QMap>

namespace pane::daemon {
namespace {

constexpr const char* serviceName = "org.pane.Settings";
constexpr const char* objectPath = "/org/pane/Settings/Display";
constexpr const char* inputsPath = "/org/pane/Settings/Inputs";
constexpr const char* autoRotateKey = "auto_rotate";
constexpr const char* transformKey = "transform";
constexpr const char* rotationOffsetKey = "rotation_offset";

} // namespace

Daemon::Daemon(QObject* parent) : QObject{parent} {
	store_ = new SettingsStore{SettingsStore::defaultFilePath(), this};
	client_ = new CompositorClient{this};
	inputClient_ = new InputClient{this};
	sensor_ = new SensorMonitor{this};
	service_ = new DisplayService{client_, store_, sensor_, this};
	inputService_ = new InputService{inputClient_, store_, this};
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
	if (!bus.registerObject(QString::fromLatin1(inputsPath), inputService_,
			QDBusConnection::ExportAllSlots |
				QDBusConnection::ExportAllSignals)) {
		qCritical() << "Failed to export" << inputsPath;
		return false;
	}
	connect(client_, &CompositorClient::outputsChanged, service_,
		&DisplayService::OutputsChanged);
	connect(client_, &CompositorClient::outputChanged, service_,
		&DisplayService::OutputChanged);
	connect(client_, &CompositorClient::outputsChanged, this,
		&Daemon::applyStoredConfigs);
	connect(client_, &CompositorClient::touchDevicesChanged, this,
		&Daemon::applyStoredTouch);
	connect(client_, &CompositorClient::touchDevicesChanged, service_,
		&DisplayService::TouchDevicesChanged);
	connect(inputClient_, &InputClient::tapToClickChanged, inputService_,
		&InputService::TapToClickChanged);
	connect(sensor_, &SensorMonitor::orientationChanged, this,
		&Daemon::applyOrientation);
	if (!client_->waitForCompositor(10000)) {
		qWarning() << "Compositor display API not found, running idle";
	} else {
		applyStoredConfigs();
		applyStoredInputs();
	}
	if (!sensor_->start()) {
		qInfo() << "Continuing without the orientation sensor";
	}
	return true;
}

void Daemon::applyStoredConfigs() {
	const QStringList connected = client_->outputs();
	QMap<QString, QString> ids;
	for (const QString& name : connected) {
		ids.insert(name, MonitorId::fromInfo(name, client_->outputInfo(name)));
	}
	bool migrated = false;
	for (const QString& name : connected) {
		const QString& id = ids[name];
		QVariantMap stored = store_->monitorConfig(id);
		if (stored.isEmpty()) {
			// Lazily promote version-1 entries keyed by connector
			// name. Positions do not survive: updateMonitorConfig
			// drops x/y by policy.
			const QVariantMap legacy = store_->legacyOutputConfig(name);
			if (!legacy.isEmpty()) {
				store_->updateMonitorConfig(id, legacy);
				store_->dropLegacyOutput(name);
				migrated = true;
				stored = store_->monitorConfig(id);
			}
		}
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
				const int offset =
					stored.value(QString::fromLatin1(rotationOffsetKey), 0)
						.toInt();
				QVariantMap rotation;
				rotation.insert(QString::fromLatin1(transformKey),
					RotationOffset::apply(*transform, offset));
				client_->applyOutput(name, rotation);
			}
		}
	}
	const QString primary = store_->primary();
	if (!primary.isEmpty()) {
		if (MonitorId::isMonitorId(primary)) {
			for (const QString& name : connected) {
				if (ids[name] == primary) {
					client_->setPrimary(name);
					break;
				}
			}
		} else if (connected.contains(primary)) {
			client_->setPrimary(primary);
			store_->setPrimary(ids[primary]);
			migrated = true;
		}
	}
	if (migrated) {
		store_->save();
	}
	applyStoredTouch();
}

void Daemon::applyStoredTouch() {
	// Stored assignments and the compositor API both speak opaque
	// touch IDs; comparing against device names would drop every entry.
	QStringList liveIds;
	for (const QVariantMap& device : client_->touchDevices()) {
		liveIds.append(device.value(QStringLiteral("id")).toString());
	}
	for (const QString& name : client_->outputs()) {
		const QString id =
			MonitorId::fromInfo(name, client_->outputInfo(name));
		const QStringList stored = store_->monitorConfig(id)
									   .value(QStringLiteral("touch"))
									   .toStringList();
		if (stored.isEmpty()) {
			continue;
		}
		const QStringList filtered = filterPresentTouch(stored, liveIds);
		if (filtered.isEmpty()) {
			// None of the stored devices are present; pushing an
			// empty list would wrongly clear the manual assignment.
			continue;
		}
		client_->setOutputTouch(name, filtered);
	}
}

void Daemon::applyStoredInputs() {
	const bool enabled = store_->inputConfig()
							 .value(QStringLiteral("tap_to_click"), true)
							 .toBool();
	inputClient_->setTapToClick(enabled);
}

void Daemon::applyOrientation(unsigned transform) {
	for (const QString& name : client_->outputs()) {
		const QString id =
			MonitorId::fromInfo(name, client_->outputInfo(name));
		const QVariantMap stored = store_->monitorConfig(id);
		if (!stored.value(QString::fromLatin1(autoRotateKey), false).toBool()) {
			continue;
		}
		const int offset =
			stored.value(QString::fromLatin1(rotationOffsetKey), 0).toInt();
		QVariantMap rotation;
		rotation.insert(QString::fromLatin1(transformKey),
			RotationOffset::apply(transform, offset));
		client_->applyOutput(name, rotation);
	}
}

} // namespace pane::daemon
