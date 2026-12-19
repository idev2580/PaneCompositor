#include "pane/daemon/PulseAudioClient.hpp"

#include <pulse/ext-stream-restore.h>
#include <pulse/pulseaudio.h>

#include <QDebug>
#include <QMetaObject>
#include <QTimer>

#include <algorithm>
#include <utility>
#include <cmath>
#include <cstring>

namespace pane::daemon {
namespace {

constexpr int reconnectMs = 5000;

class MainloopLock {
public:
	explicit MainloopLock(pa_threaded_mainloop* mainloop) : mainloop_{mainloop} {
		pa_threaded_mainloop_lock(mainloop_);
	}
	~MainloopLock() { pa_threaded_mainloop_unlock(mainloop_); }
	MainloopLock(const MainloopLock&) = delete;
	MainloopLock& operator=(const MainloopLock&) = delete;

private:
	pa_threaded_mainloop* mainloop_;
};

// pa_operation_unref asserts on NULL, which the pa_context_* calls return
// when the context is not ready (e.g. the server just went away).
void unrefOperation(pa_operation* operation) {
	if (operation) {
		pa_operation_unref(operation);
	}
}

} // namespace

PulseAudioClient::PulseAudioClient(QObject* parent) : QObject{parent} {}

PulseAudioClient::~PulseAudioClient() {
	if (!mainloop_) {
		return;
	}
	// pa_threaded_mainloop_stop must run without the lock held.
	{
		MainloopLock lock{mainloop_};
		if (context_) {
			pa_context_disconnect(context_);
			pa_context_unref(context_);
			context_ = nullptr;
		}
	}
	pa_threaded_mainloop_stop(mainloop_);
	pa_threaded_mainloop_free(mainloop_);
}

void PulseAudioClient::start() {
	mainloop_ = pa_threaded_mainloop_new();
	if (!mainloop_ || pa_threaded_mainloop_start(mainloop_) < 0) {
		qWarning() << "Audio: cannot start the libpulse mainloop";
		return;
	}
	connectContext();
}

void PulseAudioClient::connectContext() {
	MainloopLock lock{mainloop_};
	if (context_) {
		pa_context_unref(context_);
	}
	context_ = pa_context_new(
		pa_threaded_mainloop_get_api(mainloop_), "pane-settings-daemon");
	if (!context_) {
		qWarning() << "Audio: cannot create a libpulse context";
		return;
	}
	pa_context_set_state_callback(context_, &PulseAudioClient::onContextState, this);
	if (pa_context_connect(context_, nullptr, PA_CONTEXT_NOFAIL, nullptr) < 0) {
		qInfo() << "Audio: sound server connection failed";
	}
}

void PulseAudioClient::onContextState(pa_context* context, void* userdata) {
	auto* self = static_cast<PulseAudioClient*>(userdata);
	switch (pa_context_get_state(context)) {
	case PA_CONTEXT_READY:
		pa_context_set_subscribe_callback(
			context,
			[](pa_context* c, pa_subscription_event_type_t type, uint32_t index,
				void* data) {
				PulseAudioClient::onSubscribe(c, static_cast<int>(type), index, data);
			},
			self);
		unrefOperation(pa_context_subscribe(context,
			static_cast<pa_subscription_mask_t>(
				PA_SUBSCRIPTION_MASK_SINK | PA_SUBSCRIPTION_MASK_SERVER),
			nullptr, nullptr));
		self->requestState();
		QMetaObject::invokeMethod(self, [self] { self->setReady(true); },
			Qt::QueuedConnection);
		break;
	case PA_CONTEXT_FAILED:
	case PA_CONTEXT_TERMINATED:
		// libpulse drops the outstanding operations without calling their
		// callbacks; a refresh in flight would otherwise block every later
		// one (requestState() waits for pendingReplies_ to reach 0).
		self->pendingReplies_ = 0;
		self->refreshAgain_ = false;
		self->refreshFailed_ = false;
		self->pendingSinks_.clear();
		self->pendingDefault_.clear();
		QMetaObject::invokeMethod(self,
			[self] {
				self->setReady(false);
				self->applyState({}, {});
				QTimer::singleShot(reconnectMs, self, [self] { self->connectContext(); });
			},
			Qt::QueuedConnection);
		break;
	default:
		break;
	}
}

void PulseAudioClient::onSubscribe(pa_context*, int, unsigned, void* userdata) {
	static_cast<PulseAudioClient*>(userdata)->requestState();
}

void PulseAudioClient::requestState() {
	if (pendingReplies_ > 0) {
		// A refresh is in flight; run one more once it finishes so the
		// change that triggered this call is not missed.
		refreshAgain_ = true;
		return;
	}
	if (!context_ || pa_context_get_state(context_) != PA_CONTEXT_READY) {
		return;
	}
	pendingSinks_.clear();
	pendingDefault_.clear();
	refreshFailed_ = false;
	pendingReplies_ = 2;
	pa_operation* serverInfo = pa_context_get_server_info(
		context_,
		[](pa_context*, const pa_server_info* info, void* data) {
			auto* self = static_cast<PulseAudioClient*>(data);
			if (info && info->default_sink_name) {
				self->pendingDefault_ = QString::fromUtf8(info->default_sink_name);
			}
			self->finishReply();
		},
		this);
	// An operation that could not be started (the context is going away)
	// never calls back: nothing is refreshed then, and pendingReplies_
	// must not keep waiting for it or every later refresh would be held.
	if (!serverInfo) {
		pendingReplies_ = 0;
		return;
	}
	unrefOperation(serverInfo);
	pa_operation* sinkInfo = pa_context_get_sink_info_list(
		context_,
		[](pa_context*, const pa_sink_info* info, int eol, void* data) {
			auto* self = static_cast<PulseAudioClient*>(data);
			if (eol == 0 && info) {
				const double loudest =
					static_cast<double>(pa_cvolume_max(&info->volume)) /
					static_cast<double>(PA_VOLUME_NORM);
				QList<quint32> channels;
				for (unsigned i = 0; i < info->volume.channels; ++i) {
					channels.append(info->volume.values[i]);
				}
				self->pendingSinks_.append(Sink{QString::fromUtf8(info->name),
					QString::fromUtf8(info->description), loudest,
					info->mute != 0, channels});
				return;
			}
			self->finishReply();
		},
		this);
	if (!sinkInfo) {
		// The server info reply still comes; it must not apply an empty
		// sink list.
		refreshFailed_ = true;
		--pendingReplies_;
		return;
	}
	unrefOperation(sinkInfo);
}

void PulseAudioClient::finishReply() {
	if (--pendingReplies_ > 0) {
		return;
	}
	if (std::exchange(refreshFailed_, false)) {
		if (refreshAgain_) {
			refreshAgain_ = false;
			requestState();
		}
		return;
	}
	QList<Sink> sinks = pendingSinks_;
	QString defaultSink = pendingDefault_;
	QMetaObject::invokeMethod(this,
		[this, sinks, defaultSink] { applyState(sinks, defaultSink); },
		Qt::QueuedConnection);
	if (refreshAgain_) {
		refreshAgain_ = false;
		requestState();
	}
}

void PulseAudioClient::applyState(QList<Sink> sinks, QString defaultSink) {
	for (const Sink& each : std::as_const(sinks)) {
		if (std::any_of(each.channelVolumes.cbegin(), each.channelVolumes.cend(),
				[](quint32 value) { return value != PA_VOLUME_MUTED; })) {
			lastAudible_.insert(each.name, each.channelVolumes);
		}
	}
	sinks_ = std::move(sinks);
	defaultSink_ = std::move(defaultSink);
	emit sinksChanged();
}

void PulseAudioClient::setReady(bool ready) {
	if (ready_ == ready) {
		return;
	}
	ready_ = ready;
	emit readyChanged();
}

bool PulseAudioClient::setVolume(const QString& sink, double fraction) {
	const auto found = std::find_if(sinks_.cbegin(), sinks_.cend(),
		[&sink](const Sink& each) { return each.name == sink; });
	if (!ready_ || found == sinks_.cend() || found->channelVolumes.isEmpty() ||
		found->channelVolumes.size() > PA_CHANNELS_MAX) {
		return false;
	}
	// Scale every channel so the loudest one reaches the target: the
	// balance between channels stays (pulseaudio-qt context.cpp does the
	// same; pa_cvolume_scale keeps the ratios).
	pa_cvolume volume;
	volume.channels = static_cast<uint8_t>(found->channelVolumes.size());
	for (int i = 0; i < found->channelVolumes.size(); ++i) {
		volume.values[i] = found->channelVolumes.at(i);
	}
	const auto target = static_cast<pa_volume_t>(std::lround(
		std::max(fraction, 0.0) * static_cast<double>(PA_VOLUME_NORM)));
	if (pa_cvolume_max(&volume) == PA_VOLUME_MUTED) {
		// From 0 nothing is left to scale: take the balance the sink had
		// before it went down to 0, if it is known.
		const QList<quint32> audible = lastAudible_.value(sink);
		if (audible.size() == found->channelVolumes.size()) {
			for (int i = 0; i < audible.size(); ++i) {
				volume.values[i] = audible.at(i);
			}
			pa_cvolume_scale(&volume, target);
		} else {
			pa_cvolume_set(&volume, volume.channels, target);
		}
	} else {
		pa_cvolume_scale(&volume, target);
	}
	const QByteArray name = sink.toUtf8();
	MainloopLock lock{mainloop_};
	if (!context_ || pa_context_get_state(context_) != PA_CONTEXT_READY) {
		return false;
	}
	unrefOperation(pa_context_set_sink_volume_by_name(
		context_, name.constData(), &volume, nullptr, nullptr));
	return true;
}

bool PulseAudioClient::setMuted(const QString& sink, bool muted) {
	if (!ready_) {
		return false;
	}
	const QByteArray name = sink.toUtf8();
	MainloopLock lock{mainloop_};
	if (!context_ || pa_context_get_state(context_) != PA_CONTEXT_READY) {
		return false;
	}
	unrefOperation(pa_context_set_sink_mute_by_name(
		context_, name.constData(), muted ? 1 : 0, nullptr, nullptr));
	return true;
}

bool PulseAudioClient::setDefaultSink(const QString& sink) {
	const bool known = std::any_of(sinks_.cbegin(), sinks_.cend(),
		[&sink](const Sink& each) { return each.name == sink; });
	if (!ready_ || !known) {
		return false;
	}
	const QByteArray name = sink.toUtf8();
	MainloopLock lock{mainloop_};
	if (!context_ || pa_context_get_state(context_) != PA_CONTEXT_READY) {
		return false;
	}
	unrefOperation(pa_context_set_default_sink(context_, name.constData(), nullptr, nullptr));
	// As pulseaudio-qt's Context::setDefaultSink (plasma-pa): streams the
	// stream-restore database pins to a sink are moved to the new one too,
	// so choosing an output moves every app's sound, not only that of apps
	// following the default.
	newDefaultSink_ = name;
	unrefOperation(pa_ext_stream_restore_read(context_,
		[](pa_context* context, const pa_ext_stream_restore_info* info, int eol, void* data) {
			if (eol != 0 || !info || !info->name ||
				std::strncmp(info->name, "sink-input-by", 13) != 0) {
				return;
			}
			auto* self = static_cast<PulseAudioClient*>(data);
			pa_ext_stream_restore_info changed = *info;
			changed.device = self->newDefaultSink_.constData();
			unrefOperation(pa_ext_stream_restore_write(
				context, PA_UPDATE_REPLACE, &changed, 1, 1, nullptr, nullptr));
		},
		this));
	return true;
}

} // namespace pane::daemon
