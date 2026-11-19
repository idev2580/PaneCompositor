#include "pane/daemon/Daemon.hpp"

#include <QCoreApplication>
#include <QDBusMetaType>
#include <QDebug>

int main(int argc, char** argv) {
	// Qt may route messages away from stderr (journald); the daemon is a
	// compositor child whose errors must land on the shared terminal.
	qputenv("QT_FORCE_STDERR_LOGGING", "1");
	qDBusRegisterMetaType<QList<QVariantMap>>();
	QCoreApplication app{argc, argv};
	QCoreApplication::setApplicationName(QStringLiteral("pane-settings-daemon"));
	QCoreApplication::setOrganizationName(QStringLiteral("pane"));
	qInfo() << "Pane Settings Daemon starting";
	pane::daemon::Daemon daemon;
	if (!daemon.start()) {
		return 1;
	}
	return app.exec();
}
