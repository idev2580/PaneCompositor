// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/Daemon.hpp"
#include "pane/daemon/PortalSettingsService.hpp"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMetaType>
#include <QDebug>
#include <QFileInfo>
#include <QMap>
#include <QProcess>
#include <QStringList>
#include <QThread>

namespace {

// Hands the login password from pam_kwallet to its kwalletd so the wallet
// opens without a prompt, as Plasma's session does (kwallet-pam's
// pam_kwallet_init, run before the shell by plasma-kwallet-pam.service).
// It does something only when the login's PAM stack ran pam_kwallet
// (PAM_KWALLET5_LOGIN). It must finish, and that kwalletd must own its bus
// name, before anything reads the keyring: otherwise D-Bus activation
// starts a second, locked kwalletd. docs/design/ControlPanel.md D47.
void startKWallet() {
	if (qEnvironmentVariableIsEmpty("PAM_KWALLET5_LOGIN")) {
		return;
	}
	const QStringList paths{
		QStringLiteral("/usr/libexec/pam_kwallet_init"),
		QStringLiteral("/usr/lib/x86_64-linux-gnu/libexec/pam_kwallet_init"),
		QStringLiteral("/usr/lib/aarch64-linux-gnu/libexec/pam_kwallet_init"),
		QStringLiteral("/usr/lib/pam_kwallet_init"),
	};
	QString found;
	for (const QString& path : paths) {
		if (QFileInfo{path}.isExecutable()) {
			found = path;
			break;
		}
	}
	if (found.isEmpty()) {
		qInfo() << "pam_kwallet_init not found; the wallet may ask for its password";
		return;
	}
	// The compositor waits 5 s for org.pane.Settings, so this waits at most
	// 2 s in all.
	QProcess init;
	init.start(found, {});
	if (!init.waitForFinished(1000)) {
		qWarning() << found << "did not finish";
		return;
	}
	if (init.exitStatus() != QProcess::NormalExit || init.exitCode() != 0) {
		qWarning() << found << "failed with exit code" << init.exitCode();
		return;
	}
	// kwalletd takes its name once it has read the environment.
	QDBusConnectionInterface* bus = QDBusConnection::sessionBus().interface();
	for (int waited = 0; waited < 1000; waited += 100) {
		if (bus && bus->isServiceRegistered(QStringLiteral("org.kde.kwalletd6"))) {
			qInfo() << "KWallet opened by pam_kwallet";
			return;
		}
		QThread::msleep(100);
	}
	qWarning() << "kwalletd6 did not appear after pam_kwallet_init";
}

} // namespace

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
	// org.pane.Compositor.Shortcuts.SetOverrides takes a{sas}.
	qDBusRegisterMetaType<QMap<QString, QStringList>>();
	// Legacy "dns" of NetworkManager before 1.48 (ConnectionForm::Target).
	qDBusRegisterMetaType<QList<uint>>();
	qDBusRegisterMetaType<QList<QByteArray>>();
	pane::daemon::PortalSettingsService::registerMetaTypes();
	QCoreApplication app{argc, argv};
	QCoreApplication::setApplicationName(QStringLiteral("pane-settings-daemon"));
	QCoreApplication::setOrganizationName(QStringLiteral("pane"));
	qInfo() << "Pane Settings Daemon starting";
	startKWallet();
	pane::daemon::Daemon daemon;
	if (!daemon.start()) {
		return 1;
	}
	return app.exec();
}
