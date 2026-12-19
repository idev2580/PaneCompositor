#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QObject>
#include <QString>

struct pa_context;
struct pa_threaded_mainloop;

namespace pane::daemon {

// libpulse client for output devices (sinks). Works against PulseAudio
// and against PipeWire through pipewire-pulse. libpulse runs its own
// thread (pa_threaded_mainloop); every callback copies what it needs and
// hands it to the Qt thread with a queued call, so the public API and
// signals are only used from the Qt thread. Reconnects every few seconds
// while the sound server is missing.
class PulseAudioClient : public QObject {
	Q_OBJECT

public:
	struct Sink {
		QString name;
		QString description;
		// Loudest channel as a fraction of PA_VOLUME_NORM (as plasma-pa,
		// pulseaudio-qt volumeobject.cpp: pa_cvolume_max); may exceed 1.0.
		double volume{};
		bool muted{};
		// Per-channel raw volumes, kept so a change keeps the balance.
		QList<quint32> channelVolumes;
	};

	explicit PulseAudioClient(QObject* parent = nullptr);
	~PulseAudioClient() override;

	void start();
	[[nodiscard]] bool isReady() const { return ready_; }
	[[nodiscard]] const QList<Sink>& sinks() const { return sinks_; }
	[[nodiscard]] const QString& defaultSink() const { return defaultSink_; }
	bool setVolume(const QString& sink, double fraction);
	bool setMuted(const QString& sink, bool muted);
	// Makes sink the server's default output (pa_context_set_default_sink).
	bool setDefaultSink(const QString& sink);

signals:
	void readyChanged();
	void sinksChanged();

private:
	static void onContextState(pa_context* context, void* userdata);
	static void onSubscribe(pa_context* context, int type, unsigned index, void* userdata);
	void connectContext();
	// Both run on the libpulse thread with the mainloop lock held.
	void requestState();
	void finishReply();
	void applyState(QList<Sink> sinks, QString defaultSink);
	void setReady(bool ready);

	pa_threaded_mainloop* mainloop_{};
	pa_context* context_{};
	bool ready_{};
	QList<Sink> sinks_;
	QString defaultSink_;
	// Collected on the libpulse thread while a sink list is in flight.
	QList<Sink> pendingSinks_;
	// The refresh in flight lost its sink list request; it is not applied.
	bool refreshFailed_ = false;
	// Channel volumes of each sink when it was last above 0 (Qt thread).
	QHash<QString, QList<quint32>> lastAudible_;
	// Sink the stream-restore entries are moved to (libpulse thread, under
	// the mainloop lock).
	QByteArray newDefaultSink_;
	QString pendingDefault_;
	int pendingReplies_{};
	bool refreshAgain_{};
};

} // namespace pane::daemon
