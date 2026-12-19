#pragma once

#include <QObject>

class QDBusInterface;

namespace pane::daemon {

// Blocking client for org.pane.Compositor.Shell: tells the compositor
// the stored main colour ("purple" or "blue") so its own drawing (the
// maximize preview) matches the shell (requirement 23).
class CompositorShellClient : public QObject {
	Q_OBJECT

public:
	explicit CompositorShellClient(QObject* parent = nullptr);

	bool setMainColor(const QString& color);

private:
	QDBusInterface* iface_{nullptr};
};

} // namespace pane::daemon
