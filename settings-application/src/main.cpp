#include "pane/settings/DisplaySettingsClient.hpp"
#include "pane/settings/InputSettingsClient.hpp"
#include "pane/settings/ShellSettingsClient.hpp"
#include "pane/settings/ShortcutSettingsClient.hpp"

#include <QDBusMetaType>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <cstdlib>

int main(int argc, char** argv) {
	qputenv("QT_FORCE_STDERR_LOGGING", "1");
	qDBusRegisterMetaType<QList<QVariantMap>>();
	QGuiApplication app{argc, argv};
	QGuiApplication::setApplicationName(QStringLiteral("pane-settings"));
	QGuiApplication::setOrganizationName(QStringLiteral("pane"));
	pane::settings::DisplaySettingsClient displayClient;
	pane::settings::InputSettingsClient inputClient;
	pane::settings::ShellSettingsClient shellClient;
	pane::settings::ShortcutSettingsClient shortcutClient;
	QQmlApplicationEngine engine;
	engine.setInitialProperties(
		{{QStringLiteral("displayClient"), QVariant::fromValue(&displayClient)},
			{QStringLiteral("inputClient"), QVariant::fromValue(&inputClient)},
			{QStringLiteral("shellClient"), QVariant::fromValue(&shellClient)},
			{QStringLiteral("shortcutClient"),
				QVariant::fromValue(&shortcutClient)}});
	engine.loadFromModule(
		QStringLiteral("PaneSettings"), QStringLiteral("Main"));
	if (engine.rootObjects().isEmpty()) {
		return EXIT_FAILURE;
	}
	return app.exec();
}
