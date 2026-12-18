#include "pane/daemon/PulseAudioClient.hpp"

#include <pulse/pulseaudio.h>

#include <QDebug>
#include <QMetaObject>
#include <QTimer>

#include <algorithm>
#include <cmath>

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
		pa_operation_unref(pa_context_subscribe(context,
			static_cast<pa_subscription_mask_t>(
				PA_SUBSCRIPTION_MASK_SINK | PA_SUBSCRIPTION_MASK_SERVER),
			nullptr, nullptr));
		self->requestState();
		QMetaObject::invokeMethod(self, [self] { self->setReady(true); },
			Qt::QueuedConnection);
		break;
	case PA_CONTEXT_FAILED:
	case PA_CONTEXT_TERMINATED:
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
	pendingSinks_.clear();
	pendingDefault_.clear();
	pendingReplies_ = 2;
	pa_operation_unref(pa_context_get_server_info(
		context_,
		[](pa_context*, const pa_server_info* info, void* data) {
			auto* self = static_cast<PulseAudioClient*>(data);
			if (info && info->default_sink_name) {
				self->pendingDefault_ = QString::fromUtf8(info->default_sink_name);
			}
			self->finishReply();
		},
		this));
	pa_operation_unref(pa_context_get_sink_info_list(
		context_,
		[](pa_context*, const pa_sink_info* info, int eol, void* data) {
			auto* self = static_cast<PulseAudioClient*>(data);
			if (eol == 0 && info) {
				const double average =
					static_cast<double>(pa_cvolume_avg(&info->volume)) /
					static_cast<double>(PA_VOLUME_NORM);
				self->pendingSinks_.append(Sink{QString::fromUtf8(info->name),
					QString::fromUtf8(info->description),
					std::clamp(average, 0.0, 1.0), info->mute != 0,
					info->volume.channels});
				return;
			}
			self->finishReply();
		},
		this));
}

void PulseAudioClient::finishReply() {
	if (--pendingReplies_ > 0) {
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
	if (!ready_ || found == sinks_.cend() || found->channels == 0) {
		return false;
	}
	pa_cvolume volume;
	pa_cvolume_set(&volume, found->channels,
		static_cast<pa_volume_t>(std::lround(
			std::clamp(fraction, 0.0, 1.0) * static_cast<double>(PA_VOLUME_NORM))));
	const QByteArray name = sink.toUtf8();
	MainloopLock lock{mainloop_};
	pa_operation_unref(pa_context_set_sink_volume_by_name(
		context_, name.constData(), &volume, nullptr, nullptr));
	return true;
}

bool PulseAudioClient::setMuted(const QString& sink, bool muted) {
	if (!ready_) {
		return false;
	}
	const QByteArray name = sink.toUtf8();
	MainloopLock lock{mainloop_};
	pa_operation_unref(pa_context_set_sink_mute_by_name(
		context_, name.constData(), muted ? 1 : 0, nullptr, nullptr));
	return true;
}

} // namespace pane::daemon
