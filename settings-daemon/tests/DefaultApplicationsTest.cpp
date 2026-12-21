// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/DefaultApplicationsService.hpp"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingReply>
#include <QTemporaryDir>
#include <QTest>

class DefaultApplicationsTest : public QObject {
	Q_OBJECT

private slots:
	void associations() {
		QTemporaryDir home;
		QVERIFY(home.isValid());
		qputenv("HOME", home.path().toUtf8());
		qputenv("XDG_CURRENT_DESKTOP", "Pane");
		qputenv("XDG_CONFIG_HOME", home.filePath("config").toUtf8());
		qputenv("XDG_CONFIG_DIRS", home.filePath("etc").toUtf8());
		qputenv("XDG_DATA_HOME", home.filePath("local").toUtf8());
		qputenv("XDG_DATA_DIRS", home.filePath("share").toUtf8());
		qunsetenv("KDE_FULL_SESSION");
		QVERIFY(QDir{home.path()}.mkpath("share/applications"));
		QVERIFY(QDir{home.path()}.mkpath("config"));
		auto write = [&](const QString& path, const QByteArray& data) {
			QFile file{home.filePath(path)};
			QVERIFY(file.open(QIODevice::WriteOnly));
			QCOMPARE(file.write(data), data.size());
		};
		const QByteArray entry = "[Desktop Entry]\nType=Application\nName=Test\n"
			"Exec=/bin/true %f\nMimeType=image/png;image/jpeg;\n";
		write("share/applications/test-one.desktop", entry + "NoDisplay=true\n");
		write("share/applications/test-two.desktop", entry);
		write("share/applications/test-hidden.desktop", entry + "Hidden=true\n");
		write("config/mimeapps.list", "[Default Applications]\ntext/plain=keep.desktop;\n");

		pane::daemon::DefaultApplicationsService service;
		auto bus = QDBusConnection::sessionBus();
		QVERIFY(bus.registerObject("/apps", &service, QDBusConnection::ExportAllSlots));
		auto client = QDBusConnection::connectToBus(QDBusConnection::SessionBus, "client");
		auto request = QDBusMessage::createMethodCall(bus.baseService(), "/apps",
			"org.pane.Settings.DefaultApplications", "GetApplications");
		QDBusPendingReply<QVariantMap> reply = client.asyncCall(request);
		QTRY_VERIFY(reply.isFinished());
		QVERIFY2(!reply.isError(), qPrintable(reply.error().message()));
		const auto apps = reply.value();
		QCOMPARE(apps.size(), 2);
		QVERIFY(apps.contains("test-one.desktop"));
		const QStringList images{"image/png", "image/jpeg"};
		QVERIFY(service.SetDefault(images, "test-hidden.desktop").isEmpty());
		QVERIFY(service.SetDefault({"text/plain"}, "test-two.desktop").isEmpty());
		QVERIFY(service.GetDefaults({"--help"}).isEmpty());
		auto change = QDBusMessage::createMethodCall(bus.baseService(), "/apps",
			"org.pane.Settings.DefaultApplications", "SetDefault");
		change << images << QStringLiteral("test-two.desktop");
		QDBusPendingReply<QVariantMap> saved = client.asyncCall(change);
		QTRY_VERIFY(saved.isFinished());
		QVERIFY2(!saved.isError(), qPrintable(saved.error().message()));
		const auto result = saved.value();
		QVERIFY(result.value("saved").toBool());
		for (const auto& type : images) {
			QCOMPARE(qdbus_cast<QVariantMap>(result.value("defaults")).value(type).toString(), "test-two.desktop");
		}
		QFile config{home.filePath("config/mimeapps.list")};
		QVERIFY(config.open(QIODevice::ReadOnly));
		QVERIFY(config.readAll().contains("text/plain=keep.desktop;"));
	}
};

QTEST_GUILESS_MAIN(DefaultApplicationsTest)
#include "DefaultApplicationsTest.moc"
