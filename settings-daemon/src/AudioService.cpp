#include "pane/daemon/AudioService.hpp"

#include "pane/daemon/PulseAudioClient.hpp"

#include <algorithm>

namespace pane::daemon {

AudioService::AudioService(QObject* parent)
	: QObject{parent}, client_{new PulseAudioClient{this}} {
	connect(client_, &PulseAudioClient::readyChanged, this,
		&AudioService::AvailableChanged);
	// libpulse reports one "sink changed" for both list and volume
	// changes; both signals are raised and clients re-read what they use.
	connect(client_, &PulseAudioClient::sinksChanged, this, [this] {
		emit DevicesChanged();
		emit VolumeChanged();
	});
}

void AudioService::start() {
	client_->start();
}

bool AudioService::GetAvailable() {
	return client_->isReady();
}

QList<QVariantMap> AudioService::GetDevices() {
	QList<QVariantMap> result;
	for (const PulseAudioClient::Sink& sink : client_->sinks()) {
		result.append(QVariantMap{
			{QStringLiteral("device"), sink.name},
			{QStringLiteral("label"), sink.description},
			{QStringLiteral("default"), sink.name == client_->defaultSink()},
		});
	}
	return result;
}

QString AudioService::GetDefaultDevice() {
	return client_->defaultSink();
}

bool AudioService::SetDefaultDevice(const QString& device) {
	return client_->setDefaultSink(device);
}

double AudioService::GetVolume(const QString& device) {
	for (const PulseAudioClient::Sink& sink : client_->sinks()) {
		if (sink.name == device) {
			// The slider ends at 100%; a sink set louder elsewhere shows full.
			return std::min(sink.volume, 1.0);
		}
	}
	return -1.0;
}

bool AudioService::SetVolume(const QString& device, double value) {
	if (value < 0.0 || value > 1.0) {
		return false;
	}
	if (!client_->setVolume(device, value)) {
		return false;
	}
	// As plasma-pa's slider (ListItemBase.qml onMoved): moving to 0 mutes,
	// any other value unmutes, so a muted sink is not silently "turned up".
	client_->setMuted(device, value == 0.0);
	return true;
}

bool AudioService::GetMuted(const QString& device) {
	for (const PulseAudioClient::Sink& sink : client_->sinks()) {
		if (sink.name == device) {
			return sink.muted;
		}
	}
	return false;
}

bool AudioService::SetMuted(const QString& device, bool muted) {
	return client_->setMuted(device, muted);
}

} // namespace pane::daemon
