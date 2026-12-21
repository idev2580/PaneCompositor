// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/DisplayService.hpp"

#include "pane/daemon/CompositorClient.hpp"
#include "pane/daemon/HiDpiScale.hpp"
#include "pane/daemon/MonitorId.hpp"

#include <cmath>
#include "pane/daemon/OutputKind.hpp"
#include "pane/daemon/RotationOffset.hpp"
#include "pane/daemon/SensorMonitor.hpp"
#include "pane/daemon/SettingsStore.hpp"

namespace pane::daemon {
namespace {

constexpr const char* errorUnknownOutput =
	"org.pane.Settings.Display.UnknownOutput";
constexpr const char* autoRotateKey = "auto_rotate";
constexpr const char* transformKey = "transform";
constexpr const char* rotationOffsetKey = "rotation_offset";
constexpr const char* touchKey = "touch";
constexpr const char* scaleAppsKey = "scale_apps";
constexpr const char* autoHiDpiKey = "auto_scale";

} // namespace

DisplayService::DisplayService(CompositorClient* client, SettingsStore* store,
	SensorMonitor* sensor, QObject* parent)
	: QObject{parent}, client_{client}, store_{store}, sensor_{sensor} {}

QStringList DisplayService::GetOutputs() {
	return client_->outputs();
}

QVariantMap DisplayService::GetOutput(const QString& name) {
	if (!knownOutput(name)) {
		return {};
	}
	QVariantMap info = client_->outputInfo(name);
	const QString id = MonitorId::fromInfo(name, info);
	const QVariantMap stored = store_->monitorConfig(id);
	info.insert(QString::fromLatin1(autoRotateKey),
		stored.value(QString::fromLatin1(autoRotateKey), false));
	info.insert(QString::fromLatin1(rotationOffsetKey),
		stored.value(QString::fromLatin1(rotationOffsetKey), 0));
	info.insert(QString::fromLatin1(touchKey),
		stored.value(QString::fromLatin1(touchKey), QStringList{}));
	info.insert(QStringLiteral("touch_effective"), client_->outputTouch(name));
	info.insert(QStringLiteral("monitor_id"), id);
	info.insert(QStringLiteral("internal"), OutputKind::isInternalConnector(name));
	const int width = info.value(QStringLiteral("width")).toInt();
	const int height = info.value(QStringLiteral("height")).toInt();
	const int physWidth = info.value(QStringLiteral("phys_width")).toInt();
	const int physHeight = info.value(QStringLiteral("phys_height")).toInt();
	info.insert(QStringLiteral("dpi"),
		HiDpiScale::dpi(width, height, physWidth, physHeight));
	info.insert(QStringLiteral("recommended_scale"),
		HiDpiScale::recommendedScale(width, height, physWidth, physHeight));
	return info;
}

QList<QVariantMap> DisplayService::GetModes(const QString& name) {
	if (!knownOutput(name)) {
		return {};
	}
	return client_->modes(name);
}

bool DisplayService::ApplyOutput(const QString& name, const QVariantMap& config) {
	if (!knownOutput(name)) {
		return false;
	}
	const QString id =
		MonitorId::fromInfo(name, client_->outputInfo(name));
	if (config.contains(QString::fromLatin1(rotationOffsetKey)) &&
		!RotationOffset::isValid(
			config.value(QString::fromLatin1(rotationOffsetKey)).toInt())) {
		return false;
	}
	const bool autoOn =
		config.value(QString::fromLatin1(autoRotateKey), false).toBool();
	const bool hasAuto = config.contains(QString::fromLatin1(autoRotateKey));
	QVariantMap hardware = config;
	hardware.remove(QString::fromLatin1(autoRotateKey));
	hardware.remove(QString::fromLatin1(rotationOffsetKey));
	if (hasAuto && autoOn) {
		// While auto-rotate drives the orientation, a stored manual
		// transform must not win.
		hardware.remove(QString::fromLatin1(transformKey));
	}
	QVariantMap storedPatch = config;
	if (storedPatch.contains(QString::fromLatin1(rotationOffsetKey))) {
		storedPatch.insert(QString::fromLatin1(rotationOffsetKey),
			storedPatch.value(QString::fromLatin1(rotationOffsetKey)).toInt());
	}
	store_->updateMonitorConfig(id, storedPatch);
	store_->save();
	if (!hardware.isEmpty() && !client_->applyOutput(name, hardware)) {
		return false;
	}
	if (hasAuto && autoOn) {
		if (const std::optional<unsigned> transform =
				sensor_->currentTransform()) {
			const int offset = store_->monitorConfig(id)
								   .value(QString::fromLatin1(rotationOffsetKey), 0)
								   .toInt();
			QVariantMap rotation;
			rotation.insert(QString::fromLatin1(transformKey),
				RotationOffset::apply(*transform, offset));
			client_->applyOutput(name, rotation);
		}
	}
	emit OutputChanged(name);
	return true;
}

bool DisplayService::SetPrimary(const QString& name) {
	if (!name.isEmpty() && !knownOutput(name)) {
		return false;
	}
	if (!name.isEmpty()) {
		const QVariantMap info = client_->outputInfo(name);
		if (info.isEmpty()) {
			return false;
		}
		store_->setPrimary(MonitorId::fromInfo(name, info));
	} else {
		store_->setPrimary(QString{});
	}
	store_->save();
	const bool applied = client_->setPrimary(name);
	if (applied) {
		emit OutputChanged(name);
	}
	return applied;
}

QString DisplayService::GetPrimary() {
	return client_->primary();
}

QList<QVariantMap> DisplayService::GetTouchDevices() {
	return client_->touchDevices();
}

QStringList DisplayService::GetOutputTouch(const QString& name) {
	if (!knownOutput(name)) {
		return {};
	}
	return client_->outputTouch(name);
}

bool DisplayService::SetOutputTouch(
	const QString& name, const QStringList& touches) {
	if (!knownOutput(name)) {
		return false;
	}
	// Forward first: the compositor validates against live devices, so
	// only a success is worth storing. An empty list clears the manual
	// assignment (back to automatic).
	if (!client_->setOutputTouch(name, touches)) {
		return false;
	}
	const QString id =
		MonitorId::fromInfo(name, client_->outputInfo(name));
	if (touches.isEmpty()) {
		store_->clearMonitorKey(id, QString::fromLatin1(touchKey));
	} else {
		store_->updateMonitorConfig(id,
			QVariantMap{
				{QString::fromLatin1(touchKey), touches},
			});
	}
	store_->save();
	emit OutputChanged(name);
	return true;
}

bool DisplayService::knownOutput(const QString& name) {
	if (client_->outputs().contains(name)) {
		return true;
	}
	if (calledFromDBus()) {
		sendErrorReply(QString::fromLatin1(errorUnknownOutput),
			QStringLiteral("Unknown output '%1'").arg(name));
	}
	return false;
}

bool DisplayService::GetXwaylandScaleApps() {
	bool ok = false;
	const bool live = client_->xwaylandScaleApps(&ok);
	if (ok) {
		return live;
	}
	return store_->xwaylandConfig()
		.value(QString::fromLatin1(scaleAppsKey), false)
		.toBool();
}

bool DisplayService::SetXwaylandScaleApps(bool enabled) {
	store_->updateXwaylandConfig(
		QVariantMap{{QString::fromLatin1(scaleAppsKey), enabled}});
	store_->save();
	// The compositor emits XwaylandScaleAppsChanged on a change, which the
	// daemon forwards as its own signal.
	return client_->setXwaylandScaleApps(enabled);
}

bool DisplayService::GetAutoHiDpi() {
	return store_->hidpiConfig()
		.value(QString::fromLatin1(autoHiDpiKey), true)
		.toBool();
}

bool DisplayService::SetAutoHiDpi(bool enabled) {
	store_->updateHiDpiConfig(
		QVariantMap{{QString::fromLatin1(autoHiDpiKey), enabled}});
	store_->save();
	if (enabled) {
		for (const QString& name : client_->outputs()) {
			const QVariantMap info = client_->outputInfo(name);
			const QString id = MonitorId::fromInfo(name, info);
			if (store_->monitorConfig(id).contains(QStringLiteral("scale"))) {
				continue;
			}
			const double rec = HiDpiScale::recommendedScale(
				info.value(QStringLiteral("width")).toInt(),
				info.value(QStringLiteral("height")).toInt(),
				info.value(QStringLiteral("phys_width")).toInt(),
				info.value(QStringLiteral("phys_height")).toInt());
			const double current =
				info.value(QStringLiteral("scale"), 1.0).toDouble();
			if (std::abs(rec - current) > 0.01) {
				client_->applyOutput(
					name, QVariantMap{{QStringLiteral("scale"), rec}});
				emit OutputChanged(name);
			}
		}
	}
	emit AutoHiDpiChanged();
	return true;
}

} // namespace pane::daemon
