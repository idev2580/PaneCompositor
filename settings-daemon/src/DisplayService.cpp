#include "pane/daemon/DisplayService.hpp"

#include "pane/daemon/CompositorClient.hpp"
#include "pane/daemon/SensorMonitor.hpp"
#include "pane/daemon/SettingsStore.hpp"

namespace pane::daemon {
namespace {

constexpr const char* errorUnknownOutput =
	"org.pane.Settings.Display.UnknownOutput";
constexpr const char* autoRotateKey = "auto_rotate";
constexpr const char* transformKey = "transform";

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
	info.insert(QString::fromLatin1(autoRotateKey),
		store_->outputConfig(name).value(QString::fromLatin1(autoRotateKey), false));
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
	const bool autoOn =
		config.value(QString::fromLatin1(autoRotateKey), false).toBool();
	const bool hasAuto = config.contains(QString::fromLatin1(autoRotateKey));
	QVariantMap hardware = config;
	hardware.remove(QString::fromLatin1(autoRotateKey));
	if (hasAuto && autoOn) {
		// While auto-rotate drives the orientation, a stored manual
		// transform must not win.
		hardware.remove(QString::fromLatin1(transformKey));
	}
	store_->updateOutputConfig(name, config);
	store_->save();
	if (!hardware.isEmpty() && !client_->applyOutput(name, hardware)) {
		return false;
	}
	if (hasAuto && autoOn) {
		if (const std::optional<unsigned> transform =
				sensor_->currentTransform()) {
			QVariantMap rotation;
			rotation.insert(QString::fromLatin1(transformKey), *transform);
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
	store_->setPrimary(name);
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

} // namespace pane::daemon
