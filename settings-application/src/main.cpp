#include "pane/settings/DisplaySettingsClient.hpp"

#include <QDBusMetaType>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <cstdlib>

int main(int argc, char** argv) {
	qDBusRegisterMetaType<QList<QVariantMap>>();
	QGuiApplication app{argc, argv};
	QGuiApplication::setApplicationName(QStringLiteral("pane-settings"));
	QGuiApplication::setOrganizationName(QStringLiteral("pane"));
	pane::settings::DisplaySettingsClient client;
	QQmlApplicationEngine engine;
	engine.rootContext()->setContextProperty(
		QStringLiteral("displayClient"), &client);
	engine.loadFromModule(
		QStringLiteral("PaneSettings"), QStringLiteral("Main"));
	if (engine.rootObjects().isEmpty()) {
		return EXIT_FAILURE;
	}
	return app.exec();
}
