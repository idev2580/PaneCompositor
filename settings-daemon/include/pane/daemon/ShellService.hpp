#pragma once

#include <QObject>

namespace pane::daemon {

class SettingsStore;

// Session-bus policy endpoint: org.pane.Settings.Shell at
// /org/pane/Settings/Shell. Every change is stored first; the shell
// applies it live by watching the change signals. Unlike inputs, there
// is no compositor forwarding: the shell is the only consumer.
class ShellService : public QObject {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.pane.Settings.Shell")

public:
	explicit ShellService(SettingsStore* store, QObject* parent = nullptr);

public slots:
	QString GetBarPosition();
	bool SetBarPosition(const QString& position);
	QString GetBarMonitors();
	bool SetBarMonitors(const QString& monitors);
	// "dark" or "light": the shell colour scheme (requirement 23).
	QString GetColorScheme();
	bool SetColorScheme(const QString& scheme);
	// "purple" (default) or "blue": the main colour of the scheme.
	QString GetMainColor();
	bool SetMainColor(const QString& color);

signals:
	void BarPositionChanged();
	void BarMonitorsChanged();
	void ColorSchemeChanged();
	void MainColorChanged();

private:
	SettingsStore* store_;
};

} // namespace pane::daemon
