// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/VirtualKeyboardCatalog.hpp"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

using pane::daemon::VirtualKeyboardCatalog;

class VirtualKeyboardCatalogTest : public QObject {
	Q_OBJECT

private slots:
	void discoversAndShadowsVirtualKeyboards();
};

namespace {

void writeFile(const QString& path, const char* content) {
	QFile file{path};
	QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
	file.write(content);
}

} // namespace

void VirtualKeyboardCatalogTest::discoversAndShadowsVirtualKeyboards() {
	const QTemporaryDir root;
	QVERIFY(root.isValid());
	const QString userDir = root.filePath(QStringLiteral("user"));
	const QString sysDir = root.filePath(QStringLiteral("system"));
	QVERIFY(QDir().mkpath(userDir));
	QVERIFY(QDir().mkpath(sysDir));

	writeFile(sysDir + QStringLiteral("/org.fcitx.Fcitx5.desktop"),
		"[Desktop Entry]\n"
		"Type=Application\n"
		"Name=Fcitx 5\n"
		"Exec=/usr/bin/fcitx5\n"
		"X-KDE-Wayland-VirtualKeyboard=true\n");
	writeFile(sysDir + QStringLiteral("/ibus.desktop"),
		"[Desktop Entry]\n"
		"Type=Application\n"
		"Name=IBus Wayland\n"
		"Exec=/usr/libexec/ibus/ibus-ui-gtk3\n"
		"X-KDE-Wayland-VirtualKeyboard=true\n");
	writeFile(sysDir + QStringLiteral("/regular.desktop"),
		"[Desktop Entry]\n"
		"Type=Application\n"
		"Name=Regular App\n"
		"Exec=/usr/bin/app\n");
	// User override hides ibus.desktop.
	writeFile(userDir + QStringLiteral("/ibus.desktop"),
		"[Desktop Entry]\n"
		"Type=Application\n"
		"Name=IBus Wayland\n"
		"Hidden=true\n"
		"X-KDE-Wayland-VirtualKeyboard=true\n");

	const QList<QVariantMap> found =
		VirtualKeyboardCatalog::list(QStringList{userDir, sysDir});
	QCOMPARE(found.size(), 1);
	QCOMPARE(found[0].value(QStringLiteral("name")).toString(),
		QStringLiteral("Fcitx 5"));
	QCOMPARE(found[0].value(QStringLiteral("id")).toString(),
		sysDir + QStringLiteral("/org.fcitx.Fcitx5.desktop"));
}

QTEST_MAIN(VirtualKeyboardCatalogTest)

#include "VirtualKeyboardCatalogTest.moc"
