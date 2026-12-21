// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/portal/ColorSchemeClient.hpp"
#include "pane/portal/ConsentDialogController.hpp"
#include "pane/portal/ConsentWindow.hpp"
#include "pane/portal/PortalSessionsDbus.hpp"
#include "pane/portal/PortalTypes.hpp"
#include "pane/portal/RemoteDesktopPortal.hpp"
#include "pane/portal/ScreenCastPortal.hpp"
#include "pane/portal/ScreenshotPortal.hpp"
#include "pane/portal/SessionManager.hpp"
#include "pane/portal/SettingsPortal.hpp"

#include <QDBusConnection>
#include <QDebug>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>

#include <csignal>

namespace {

constexpr const char* portalBusName = "org.freedesktop.impl.portal.desktop.pane";
constexpr const char* portalObjectPath = "/org/freedesktop/portal/desktop";

} // namespace

int main(int argc, char* argv[]) {
	std::signal(SIGPIPE, SIG_IGN);
	QQuickStyle::setStyle(QStringLiteral("Basic"));
	QGuiApplication app{argc, argv};
	app.setApplicationName(QStringLiteral("pane-portal"));
	app.setQuitOnLastWindowClosed(false);

	pane::portal::registerPortalMetaTypes();

	pane::portal::ColorSchemeClient colors;
	pane::portal::SessionManager sessions;
	sessions.initializeRuntime();
	pane::portal::ConsentDialogController consent;

	QQmlApplicationEngine engine;
	pane::portal::ConsentWindow window{engine, consent, colors};
	if (!window.load()) {
		qCritical() << "pane-portal: failed to load ConsentDialog.qml";
		return 1;
	}

	QObject desktopRoot;
	new pane::portal::SettingsPortal{&colors, &desktopRoot};
	new pane::portal::ScreenshotPortal{sessions, consent, &desktopRoot};
	new pane::portal::ScreenCastPortal{sessions, consent, &desktopRoot};
	new pane::portal::RemoteDesktopPortal{sessions, consent, &desktopRoot};

	pane::portal::PortalSessionsDbus sessionsDbus{sessions};

	QDBusConnection bus = QDBusConnection::sessionBus();
	if (!bus.registerObject(QString::fromLatin1(portalObjectPath), &desktopRoot,
			QDBusConnection::ExportAdaptors)) {
		qCritical() << "pane-portal: failed to register" << portalObjectPath;
		return 1;
	}
	if (!bus.registerService(QString::fromLatin1(portalBusName))) {
		qCritical() << "pane-portal: failed to own" << portalBusName;
		return 1;
	}

	if (!bus.registerObject(
			QString::fromLatin1(pane::portal::PortalSessionsDbus::objectPath),
			&sessionsDbus,
			QDBusConnection::ExportAllSlots |
				QDBusConnection::ExportAllSignals)) {
		qWarning() << "pane-portal: failed to export"
				   << pane::portal::PortalSessionsDbus::objectPath;
	} else if (!bus.registerService(QString::fromLatin1(
				   pane::portal::PortalSessionsDbus::serviceName))) {
		qWarning() << "pane-portal: failed to own"
				   << pane::portal::PortalSessionsDbus::serviceName;
	}

	colors.refresh();
	qInfo() << "pane-portal ready on" << portalBusName;
	return app.exec();
}
