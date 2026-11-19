#pragma once

#include <QObject>

namespace pane::daemon {

class InputClient;
class SettingsStore;

// Session-bus policy endpoint: org.pane.Settings.Inputs at
// /org/pane/Settings/Inputs. Every change is stored first and then
// forwarded to the compositor. All settings here are global policy,
// not per-device configuration.
class InputService : public QObject {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.pane.Settings.Inputs")

public:
	InputService(InputClient* client, SettingsStore* store,
		QObject* parent = nullptr);

public slots:
	bool GetTapToClick();
	bool SetTapToClick(bool enabled);

signals:
	void TapToClickChanged();

private:
	InputClient* client_;
	SettingsStore* store_;
};

} // namespace pane::daemon
