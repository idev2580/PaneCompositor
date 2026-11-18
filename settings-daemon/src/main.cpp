#include "pane/daemon/Daemon.hpp"

#include <QCoreApplication>
#include <QDBusMetaType>

int main(int argc, char** argv) {
	qDBusRegisterMetaType<QList<QVariantMap>>();
	QCoreApplication app{argc, argv};
	QCoreApplication::setApplicationName(QStringLiteral("pane-settings-daemon"));
	QCoreApplication::setOrganizationName(QStringLiteral("pane"));
	pane::daemon::Daemon daemon;
	if (!daemon.start()) {
		return 1;
	}
	return app.exec();
}
