// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "PowerProfiles.hpp"
#include "pane/settings/DaemonObject.hpp"
#include "pane/settings/DisplaySettingsClient.hpp"
#include "pane/settings/InputSettingsClient.hpp"
#include "pane/settings/PowerSettingsClient.hpp"
#include "pane/settings/LockSettingsClient.hpp"
#include "pane/settings/ShellSettingsClient.hpp"
#include "pane/settings/ShortcutSettingsClient.hpp"

#include <QCommandLineParser>
#include <QDBusMetaType>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <cstdlib>

int main(int argc, char** argv) {
	qputenv("QT_FORCE_STDERR_LOGGING", "1");
	qDBusRegisterMetaType<QList<QVariantMap>>();
	QGuiApplication app{argc, argv};
	QGuiApplication::setApplicationName(QStringLiteral("pane-settings"));
	QGuiApplication::setDesktopFileName(QStringLiteral("pane-settings"));
	QGuiApplication::setOrganizationName(QStringLiteral("pane"));
	pane::settings::DisplaySettingsClient displayClient;
	pane::settings::InputSettingsClient inputClient;
	pane::settings::ShellSettingsClient shellClient;
	pane::settings::ShortcutSettingsClient shortcutClient;

	// The control panel opens a page this way (NetworkControl::openSettings).
	QCommandLineParser parser;
	parser.addHelpOption();
	const QCommandLineOption pageOption{QStringLiteral("page"),
		QStringLiteral("Category to open: display, inputs, network, bluetooth, "
					   "sound, brightness, shell, default-apps, shortcuts, lock or power."),
		QStringLiteral("category")};
	const QCommandLineOption connectionOption{QStringLiteral("connection"),
		QStringLiteral("Network page: saved connection to edit."), QStringLiteral("uuid")};
	const QCommandLineOption newWifiOption{QStringLiteral("new-wifi"),
		QStringLiteral("Network page: Wi-Fi network to add."), QStringLiteral("ssid")};
	parser.addOptions({pageOption, connectionOption, newWifiOption});
	parser.process(app);

	// Pages that call the daemon by method name (DaemonObject.hpp).
	pane::settings::DaemonObject applications{QStringLiteral("DefaultApplications"), {}};
	pane::settings::DaemonObject network{QStringLiteral("Network"),
		{QStringLiteral("WifiAvailableChanged"), QStringLiteral("WifiEnabledChanged"),
			QStringLiteral("NetworksChanged"), QStringLiteral("ScanningChanged"),
			QStringLiteral("ConnectionsChanged"), QStringLiteral("ConnectionUpdateFinished")}};
	pane::settings::DaemonObject bluetooth{QStringLiteral("Bluetooth"),
		{QStringLiteral("AvailableChanged"), QStringLiteral("PoweredChanged"),
			QStringLiteral("DiscoveringChanged"), QStringLiteral("AdapterChanged"),
			QStringLiteral("DevicesChanged")}};
	pane::settings::DaemonObject audio{QStringLiteral("Audio"),
		{QStringLiteral("AvailableChanged"), QStringLiteral("DevicesChanged"),
			QStringLiteral("VolumeChanged")}};
	pane::settings::DaemonObject brightness{QStringLiteral("Brightness"),
		{QStringLiteral("DevicesChanged"), QStringLiteral("BrightnessChanged")}};

	pane::settings::PowerSettingsClient powerClient;
	pane::settings::LockSettingsClient lockClient;
	pane::PowerProfiles powerProfiles;
	QQmlApplicationEngine engine;
	engine.setInitialProperties(
		{{QStringLiteral("powerProfiles"), QVariant::fromValue(&powerProfiles)},
			{QStringLiteral("displayClient"), QVariant::fromValue(&displayClient)},
			{QStringLiteral("inputClient"), QVariant::fromValue(&inputClient)},
			{QStringLiteral("shellClient"), QVariant::fromValue(&shellClient)},
			{QStringLiteral("shortcutClient"),
				QVariant::fromValue(&shortcutClient)},
			{QStringLiteral("applicationsObject"), QVariant::fromValue(&applications)},
			{QStringLiteral("networkObject"), QVariant::fromValue(&network)},
			{QStringLiteral("bluetoothObject"), QVariant::fromValue(&bluetooth)},
			{QStringLiteral("audioObject"), QVariant::fromValue(&audio)},
			{QStringLiteral("brightnessObject"), QVariant::fromValue(&brightness)},
			{QStringLiteral("startPage"), parser.value(pageOption)},
			{QStringLiteral("startConnection"), parser.value(connectionOption)},
			{QStringLiteral("startNewWifi"), parser.value(newWifiOption)},
			{QStringLiteral("powerClient"), QVariant::fromValue(&powerClient)},
			{QStringLiteral("lockClient"), QVariant::fromValue(&lockClient)}});
	engine.loadFromModule(
		QStringLiteral("PaneSettings"), QStringLiteral("Main"));
	if (engine.rootObjects().isEmpty()) {
		return EXIT_FAILURE;
	}
	return app.exec();
}
