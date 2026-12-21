// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/AudioService.hpp"

#include "pane/daemon/PulseAudioClient.hpp"

#include <algorithm>
#include <cmath>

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

void AudioService::stepDefaultVolume(double delta) {
	const QString device = GetDefaultDevice();
	if (device.isEmpty()) {
		return;
	}
	const double current = GetVolume(device);
	if (current < 0.0) {
		return;
	}
	const double next =
		std::round(std::clamp(current + delta, 0.0, 1.0) * 100.0) / 100.0;
	SetVolume(device, next);
}

void AudioService::toggleDefaultMute() {
	const QString device = GetDefaultDevice();
	if (device.isEmpty()) {
		return;
	}
	SetMuted(device, !GetMuted(device));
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

QList<QVariantMap> AudioService::GetInputDevices() {
	QList<QVariantMap> result;
	for (const PulseAudioClient::Sink& source : client_->sources()) {
		result.append(QVariantMap{
			{QStringLiteral("device"), source.name},
			{QStringLiteral("label"), source.description},
			{QStringLiteral("default"), source.name == client_->defaultSource()},
		});
	}
	return result;
}

QString AudioService::GetDefaultInputDevice() {
	return client_->defaultSource();
}

bool AudioService::SetDefaultInputDevice(const QString& device) {
	return client_->setDefaultSource(device);
}

double AudioService::GetInputVolume(const QString& device) {
	for (const PulseAudioClient::Sink& source : client_->sources()) {
		if (source.name == device) {
			return std::min(source.volume, 1.0);
		}
	}
	return -1.0;
}

bool AudioService::SetInputVolume(const QString& device, double value) {
	if (value < 0.0 || value > 1.0 || !client_->setSourceVolume(device, value)) {
		return false;
	}
	client_->setSourceMuted(device, value == 0.0);
	return true;
}

bool AudioService::GetInputMuted(const QString& device) {
	for (const PulseAudioClient::Sink& source : client_->sources()) {
		if (source.name == device) {
			return source.muted;
		}
	}
	return false;
}

bool AudioService::SetInputMuted(const QString& device, bool muted) {
	return client_->setSourceMuted(device, muted);
}

} // namespace pane::daemon
