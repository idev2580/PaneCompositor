#include "pane/daemon/Daemon.hpp"

#include <QCoreApplication>
#include <QDBusMetaType>
#include <QDebug>

int main(int argc, char** argv) {
	// Qt may route messages away from stderr (journald); the daemon is a
	// compositor child whose errors must land on the shared terminal.
	qputenv("QT_FORCE_STDERR_LOGGING", "1");
	// Plasma's network passwords are in KWallet (plasma-nm writes them with
	// QtKeychain's KWallet backend). Outside a KDE session QtKeychain picks
	// the Secret Service (libsecret) backend instead, whose lookup schema
	// does not match those entries. QTKEYCHAIN_BACKEND is QtKeychain's own
	// override (keychain_unix.cpp detectKeyringBackend()).
	// See docs/design/ControlPanel.md D29.
	if (qEnvironmentVariableIsEmpty("QTKEYCHAIN_BACKEND")) {
		qputenv("QTKEYCHAIN_BACKEND", "kwallet6");
	}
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
