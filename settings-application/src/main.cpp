#include "pane/settings/DisplaySettingsClient.hpp"
#include "pane/settings/InputSettingsClient.hpp"

#include <QDBusMetaType>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <cstdlib>

int main(int argc, char** argv) {
	qDBusRegisterMetaType<QList<QVariantMap>>();
	QGuiApplication app{argc, argv};
	QGuiApplication::setApplicationName(QStringLiteral("pane-settings"));
	QGuiApplication::setOrganizationName(QStringLiteral("pane"));
	pane::settings::DisplaySettingsClient displayClient;
	pane::settings::InputSettingsClient inputClient;
	QQmlApplicationEngine engine;
	engine.setInitialProperties(
		{{QStringLiteral("displayClient"), QVariant::fromValue(&displayClient)},
			{QStringLiteral("inputClient"), QVariant::fromValue(&inputClient)}});
	engine.loadFromModule(
		QStringLiteral("PaneSettings"), QStringLiteral("Main"));
	if (engine.rootObjects().isEmpty()) {
		return EXIT_FAILURE;
	}
	return app.exec();
}
