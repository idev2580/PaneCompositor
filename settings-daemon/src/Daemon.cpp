// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/Daemon.hpp"

#include "pane/daemon/AudioService.hpp"
#include "pane/daemon/BatteryService.hpp"
#include "pane/daemon/BluetoothService.hpp"
#include "pane/daemon/BrightnessService.hpp"
#include "pane/daemon/CompositorClient.hpp"
#include "pane/daemon/DisplayService.hpp"
#include "pane/daemon/DefaultApplicationsService.hpp"
#include "pane/daemon/HiDpiScale.hpp"

#include <cmath>
#include "pane/daemon/InputClient.hpp"
#include "pane/daemon/CompositorShellClient.hpp"
#include "pane/daemon/InputService.hpp"
#include "pane/daemon/MonitorId.hpp"
#include "pane/daemon/NetworkService.hpp"
#include "pane/daemon/PortalSettingsService.hpp"
#include "pane/daemon/PowerClient.hpp"
#include "pane/daemon/PowerService.hpp"
#include "pane/daemon/RotationOffset.hpp"
#include "pane/daemon/SensorMonitor.hpp"
#include "pane/daemon/SettingsStore.hpp"
#include "pane/daemon/LockService.hpp"
#include "pane/daemon/SessionClient.hpp"
#include "pane/daemon/ShellService.hpp"
#include "pane/daemon/ShortcutClient.hpp"
#include "pane/daemon/ShortcutService.hpp"
#include "pane/daemon/TouchRestore.hpp"

#include <QDBusConnection>
#include <QDBusServiceWatcher>
#include <QDebug>
#include <QList>
#include <QMap>
#include <QPair>

namespace pane::daemon {
namespace {

constexpr const char* serviceName = "org.pane.Settings";
constexpr const char* objectPath = "/org/pane/Settings/Display";
constexpr const char* inputsPath = "/org/pane/Settings/Inputs";
constexpr const char* shellPath = "/org/pane/Settings/Shell";
constexpr const char* lockPath = "/org/pane/Settings/Lock";
constexpr const char* networkPath = "/org/pane/Settings/Network";
constexpr const char* bluetoothPath = "/org/pane/Settings/Bluetooth";
constexpr const char* brightnessPath = "/org/pane/Settings/Brightness";
constexpr const char* audioPath = "/org/pane/Settings/Audio";
constexpr const char* batteryPath = "/org/pane/Settings/Battery";
constexpr const char* shortcutsPath = "/org/pane/Settings/Shortcuts";
constexpr const char* powerPath = "/org/pane/Settings/Power";
constexpr const char* autoRotateKey = "auto_rotate";
constexpr const char* transformKey = "transform";
constexpr const char* rotationOffsetKey = "rotation_offset";
constexpr double mediaKeyStep = 0.05;

} // namespace

Daemon::Daemon(QObject* parent) : QObject{parent} {
	qInfo() << "Startup: constructing daemon components";
	qInfo() << "Startup: new SettingsStore begin";
	store_ = new SettingsStore{SettingsStore::defaultFilePath(), this};
	qInfo() << "Startup: new SettingsStore done";
	qInfo() << "Startup: new CompositorClient begin";
	client_ = new CompositorClient{this};
	qInfo() << "Startup: new CompositorClient done";
	qInfo() << "Startup: new InputClient begin";
	inputClient_ = new InputClient{this};
	qInfo() << "Startup: new InputClient done";
	compositorShell_ = new CompositorShellClient{this};
	qInfo() << "Startup: new SensorMonitor begin";
	sensor_ = new SensorMonitor{this};
	qInfo() << "Startup: new SensorMonitor done";
	qInfo() << "Startup: new DisplayService begin";
	service_ = new DisplayService{client_, store_, sensor_, this};
	qInfo() << "Startup: new DisplayService done";
	qInfo() << "Startup: new InputService begin";
	inputService_ = new InputService{inputClient_, store_, this};
	qInfo() << "Startup: new InputService done";
	qInfo() << "Startup: new ShellService begin";
	shellService_ = new ShellService{store_, this};
	qInfo() << "Startup: new ShellService done";
	portalSettingsService_ = new PortalSettingsService{shellService_, this};
	powerClient_ = new PowerClient{this};
	powerService_ = new PowerService{powerClient_, store_, this};
	sessionClient_ = new SessionClient{this};
	lockService_ = new LockService{sessionClient_, store_, this};
	networkService_ = new NetworkService{this};
	bluetoothService_ = new BluetoothService{this};
	brightnessService_ = new BrightnessService{client_, store_, this};
	audioService_ = new AudioService{this};
	batteryService_ = new BatteryService{this};
	shortcutClient_ = new ShortcutClient{this};
	shortcutService_ = new ShortcutService{shortcutClient_, store_, this};
	qInfo() << "Startup: quick control services constructed";
}

bool Daemon::start() {
	qInfo() << "Startup: Daemon::start entered";
	qInfo() << "Startup: loading stored settings";
	if (!store_->load()) {
		qWarning() << "Stored settings unreadable, starting fresh";
	}
	qInfo() << "Startup: stored settings loaded";
	QDBusConnection bus = QDBusConnection::sessionBus();
	qInfo() << "Startup: exporting objects";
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
	if (!bus.registerObject(QString::fromLatin1(shellPath), shellService_,
			QDBusConnection::ExportAllSlots |
				QDBusConnection::ExportAllSignals)) {
		qCritical() << "Failed to export" << shellPath;
		return false;
	}
	const QList<QPair<const char*, QObject*>> controls{
		{networkPath, networkService_},
		{"/org/pane/Settings/DefaultApplications", new DefaultApplicationsService{this}},
		{bluetoothPath, bluetoothService_},
		{brightnessPath, brightnessService_},
		{audioPath, audioService_},
		{batteryPath, batteryService_},
		{shortcutsPath, shortcutService_},
		{powerPath, powerService_},
		{lockPath, lockService_},
	};
	for (const auto& [path, object] : controls) {
		if (!bus.registerObject(QString::fromLatin1(path), object,
				QDBusConnection::ExportAllSlots |
					QDBusConnection::ExportAllSignals)) {
			qCritical() << "Failed to export" << path;
			return false;
		}
	}
	qInfo() << "Startup: objects exported";
	if (!bus.registerObject(
			QString::fromLatin1(PortalSettingsService::objectPath),
			portalSettingsService_,
			QDBusConnection::ExportAllSlots |
				QDBusConnection::ExportAllSignals |
				QDBusConnection::ExportAllProperties)) {
		qWarning() << "Failed to export portal settings object at"
				   << PortalSettingsService::objectPath;
	} else if (!bus.registerService(
				   QString::fromLatin1(PortalSettingsService::serviceName))) {
		qWarning() << "Could not own portal backend bus name"
				   << PortalSettingsService::serviceName;
	} else {
		qInfo() << "Exported xdg-desktop-portal Settings backend on"
				<< PortalSettingsService::serviceName;
	}
	// The name is owned only after every object exists: clients (and the
	// compositor, which starts the shell once the name appears) never see
	// the name without its objects.
	qInfo() << "Startup: owning org.pane.Settings";
	if (!bus.registerService(QString::fromLatin1(serviceName))) {
		qCritical() << "Failed to own" << serviceName;
		return false;
	}
	qInfo() << "Startup: owned org.pane.Settings";
	qInfo() << "Startup: wiring signals";
	qInfo() << "Startup: subscribing compositor signals";
	client_->subscribe();
	inputClient_->subscribe();
	shortcutClient_->subscribe();
	qInfo() << "Startup: subscribed compositor signals";
	connect(client_, &CompositorClient::outputsChanged, service_,
		&DisplayService::OutputsChanged);
	connect(client_, &CompositorClient::outputChanged, service_,
		&DisplayService::OutputChanged);
	connect(client_, &CompositorClient::outputsChanged, this,
		&Daemon::applyStoredConfigs);
	connect(client_, &CompositorClient::outputsChanged, brightnessService_,
		&BrightnessService::refresh);
	connect(client_, &CompositorClient::touchDevicesChanged, this,
		&Daemon::applyStoredTouch);
	connect(client_, &CompositorClient::touchDevicesChanged, service_,
		&DisplayService::TouchDevicesChanged);
	connect(inputClient_, &InputClient::tapToClickChanged, inputService_,
		&InputService::TapToClickChanged);
	connect(inputClient_, &InputClient::virtualKeyboardChanged, inputService_,
		&InputService::VirtualKeyboardChanged);
	connect(inputClient_, &InputClient::oskModeChanged, inputService_,
		&InputService::OskModeChanged);
	connect(inputClient_, &InputClient::hasPhysicalKeyboardChanged,
		inputService_, &InputService::HasPhysicalKeyboardChanged);
	connect(inputClient_, &InputClient::keyRemapsChanged, inputService_,
		&InputService::KeyRemapsChanged);
	connect(inputClient_, &InputClient::mediaKeyPressed, this,
		[this](const QString& action) {
			if (action == QStringLiteral("volume_up")) {
				audioService_->stepDefaultVolume(mediaKeyStep);
			} else if (action == QStringLiteral("volume_down")) {
				audioService_->stepDefaultVolume(-mediaKeyStep);
			} else if (action == QStringLiteral("volume_mute")) {
				audioService_->toggleDefaultMute();
			} else if (action == QStringLiteral("brightness_up")) {
				brightnessService_->stepBrightness(mediaKeyStep);
			} else if (action == QStringLiteral("brightness_down")) {
				brightnessService_->stepBrightness(-mediaKeyStep);
			}
		});
	connect(client_, &CompositorClient::xwaylandScaleAppsChanged, service_,
		&DisplayService::XwaylandScaleAppsChanged);
	connect(shellService_, &ShellService::ColorSchemeChanged, this,
		&Daemon::applyStoredColors);
	connect(shellService_, &ShellService::MainColorChanged, this,
		&Daemon::applyStoredColors);
	// A compositor that comes up again under this daemon starts with its
	// default colours; send the stored ones once it owns its name.
	auto* compositorWatcher = new QDBusServiceWatcher{
		QStringLiteral("org.pane.Compositor"), QDBusConnection::sessionBus(),
		QDBusServiceWatcher::WatchForRegistration, this};
	connect(compositorWatcher, &QDBusServiceWatcher::serviceRegistered, this,
		&Daemon::applyStoredColors);
	connect(sensor_, &SensorMonitor::orientationChanged, this,
		&Daemon::applyOrientation);
	qInfo() << "Startup: waiting for compositor";
	if (!client_->waitForCompositor(10000)) {
		qWarning() << "Compositor display API not found, running idle";
	} else {
		qInfo() << "Startup: compositor found, applying stored configs";
		applyStoredConfigs();
		applyStoredInputs();
		applyStoredXwayland();
		shortcutService_->applyStored();
		powerService_->applyStored();
		lockService_->applyStored();
		applyStoredColors();
	}
	// Unlike the compositor, the quick control backends are optional:
	// each one reports itself unavailable instead of failing startup.
	brightnessService_->refresh();
	bluetoothService_->start();
	audioService_->start();
	if (!sensor_->start()) {
		qInfo() << "Continuing without the orientation sensor";
	} else {
		qInfo() << "Startup: orientation sensor ready";
	}
	qInfo() << "Settings daemon ready";
	return true;
}

void Daemon::applyStoredConfigs() {
	const QStringList connected = client_->outputs();
	QMap<QString, QString> ids;
	for (const QString& name : connected) {
		ids.insert(name, MonitorId::fromInfo(name, client_->outputInfo(name)));
	}
	const bool autoHiDpi = store_->hidpiConfig()
							   .value(QStringLiteral("auto_scale"), true)
							   .toBool();
	bool migrated = false;
	for (const QString& name : connected) {
		const QString& id = ids[name];
		const QVariantMap liveInfo = client_->outputInfo(name);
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
		QVariantMap hardware = stored;
		hardware.remove(QString::fromLatin1(autoRotateKey));
		const bool autoOn =
			stored.value(QString::fromLatin1(autoRotateKey), false).toBool();
		if (autoOn) {
			hardware.remove(QString::fromLatin1(transformKey));
		}
		if (autoHiDpi && !stored.contains(QStringLiteral("scale"))) {
			const double rec = HiDpiScale::recommendedScale(
				liveInfo.value(QStringLiteral("width")).toInt(),
				liveInfo.value(QStringLiteral("height")).toInt(),
				liveInfo.value(QStringLiteral("phys_width")).toInt(),
				liveInfo.value(QStringLiteral("phys_height")).toInt());
			const double current =
				liveInfo.value(QStringLiteral("scale"), 1.0).toDouble();
			if (std::abs(rec - current) > 0.01) {
				hardware.insert(QStringLiteral("scale"), rec);
			}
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
	const QString virtualKeyboard =
		store_->inputConfig()
			.value(QStringLiteral("virtual_keyboard"))
			.toString();
	if (!virtualKeyboard.isEmpty()) {
		inputClient_->setVirtualKeyboard(virtualKeyboard);
	}
	const QString oskMode =
		store_->inputConfig()
			.value(QStringLiteral("osk_mode"), QStringLiteral("auto"))
			.toString();
	inputClient_->setOskMode(oskMode);
	const QVariantMap keyRemaps =
		store_->inputConfig()
			.value(QStringLiteral("key_remaps"))
			.toMap();
	if (!keyRemaps.isEmpty()) {
		inputClient_->setKeyRemaps(keyRemaps);
	}
}

void Daemon::applyStoredXwayland() {
	const bool scaleApps = store_->xwaylandConfig()
							   .value(QStringLiteral("scale_apps"), false)
							   .toBool();
	client_->setXwaylandScaleApps(scaleApps);
}
void Daemon::applyStoredColors() {
	// At startup (compositor found), on a change and whenever the
	// compositor registers its bus name again.
	compositorShell_->setColorScheme(shellService_->GetColorScheme());
	compositorShell_->setMainColor(shellService_->GetMainColor());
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
