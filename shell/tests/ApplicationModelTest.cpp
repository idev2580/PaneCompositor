// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/ApplicationModel.hpp"
#include "pane/shell/ApplicationSection.hpp"
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QSettings>
#include <QtTest/QtTest>

class ApplicationModelTest final : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void sectionNames_data() {
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("section");
        QTest::newRow("numeric") << QString{"0AD"} << QString{"#"};
        QTest::newRow("symbol") << QString{"@tool"} << QString{"#"};
        QTest::newRow("empty") << QString{" "} << QString{"#"};
        QTest::newRow("latin") << QString{"firefox"} << QString{"F"};
        QTest::newRow("korean") << QString{"도움말 센터"} << QString{"ㄷ"};
        QTest::newRow("same-initial") << QString{"도구"} << QString{"ㄷ"};
        QTest::newRow("double-initial") << QString{"꾸미기"} << QString{"ㄲ"};
        QTest::newRow("decomposed") << QString{"도움말"}.normalized(QString::NormalizationForm_D) << QString{"ㄷ"};
        QTest::newRow("accent") << QString{"éditeur"} << QString{"É"};
        QTest::newRow("emoji") << QString{"😀 App"} << QString{"#"};
    }
    void sectionNames() {
        QFETCH(QString, name);
        QFETCH(QString, section);
        QCOMPARE(pane::shell::applicationSection(name), section);
    }
    void desktopEntries() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        // Keep GIO discovery isolated from the user's installed applications.
        qputenv("XDG_CONFIG_HOME", directory.path().toUtf8());
        QCoreApplication::setOrganizationName("PaneTests");
        QCoreApplication::setApplicationName("ApplicationModelTest");
        qputenv("XDG_DATA_HOME", directory.path().toUtf8());
        qputenv("XDG_DATA_DIRS", directory.path().toUtf8());
        QVERIFY(QDir{directory.path()}.mkdir("applications"));
        QFile executable{directory.filePath("launch-target")};
        QVERIFY(executable.open(QIODevice::WriteOnly));
        executable.write("#!/bin/sh\nexit 0\n");
        executable.close();
        QVERIFY(executable.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        QFile entry{directory.filePath("applications/pane-test.desktop")};
        QVERIFY(entry.open(QIODevice::WriteOnly));
        entry.write("[Desktop Entry]\nType=Application\nName=Pane Äpp\n"
                    "Icon=utilities-terminal\nCategories=Utility;Qt;\nComment=Discover web\n");
        entry.write("Exec=" + executable.fileName().toUtf8() + "\n");
        const auto marker = directory.filePath("action-ran");
        entry.write("Actions=Extra;\n\n[Desktop Action Extra]\nName=Extra Window\nExec=/usr/bin/touch " +
            marker.toUtf8() + "\n");
        entry.close();
        for (const auto& name : QStringList{"0AD", "도움말 센터", "도구"}) {
            QFile extra{directory.filePath("applications/" + name + ".desktop")};
            QVERIFY(extra.open(QIODevice::WriteOnly));
            extra.write("[Desktop Entry]\nType=Application\nName=" + name.toUtf8() +
                "\nCategories=Utility;\nExec=" + executable.fileName().toUtf8() + "\n");
        }
        // X11 apps: matched by StartupWMClass or a reverse-DNS file name.
        QFile wmClassEntry{directory.filePath("applications/legacy-tool.desktop")};
        QVERIFY(wmClassEntry.open(QIODevice::WriteOnly));
        wmClassEntry.write("[Desktop Entry]\nType=Application\nName=Legacy Tool\n"
            "StartupWMClass=LegacyToolWindow\nExec=" + executable.fileName().toUtf8() + "\n");
        wmClassEntry.close();
        QFile reverseDnsEntry{directory.filePath("applications/org.example.calc.desktop")};
        QVERIFY(reverseDnsEntry.open(QIODevice::WriteOnly));
        reverseDnsEntry.write("[Desktop Entry]\nType=Application\nName=Example Calc\nExec=" +
            executable.fileName().toUtf8() + "\n");
        reverseDnsEntry.close();
        pane::shell::ApplicationModel model;
        const QString id = QStringLiteral("pane-test.desktop");
        const auto actions = model.desktopActions(id);
        QCOMPARE(actions.size(), 1);
        QCOMPARE(actions.first().toMap().value("name").toString(), "Extra Window");
        QVERIFY(!model.launchAction(id, "Missing"));
        QVERIFY(model.launchAction(id, "Extra"));
        QTRY_VERIFY(QFile::exists(marker));
        QCOMPARE(model.rowCount(), 6);
        QCOMPARE(model.application("legacytoolwindow").value("appId").toString(),
            QString{"legacy-tool.desktop"});
        QCOMPARE(model.application("calc").value("appId").toString(),
            QString{"org.example.calc.desktop"});
        QCOMPARE(model.application("unknown-x11-class").value("iconName").toString(),
            QString{"application-x-executable"});
        QCOMPARE(model.data(model.index(0), Qt::DisplayRole).toString(), QString{"0AD"});
        QCOMPARE(model.data(model.index(0), Qt::UserRole + 5).toString(), QString{"#"});
        QStringList sections;
        for (int row = 0; row < model.rowCount(); ++row)
            sections.push_back(model.data(model.index(row), Qt::UserRole + 5).toString());
        QCOMPARE(sections.count("ㄷ"), 2);
        QCOMPARE(sections.lastIndexOf("ㄷ") - sections.indexOf("ㄷ"), 1);
        model.setQuery("Discover web");
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0), Qt::UserRole + 4).toString(), QString{"Discover web"});
        model.setQuery("Pane");
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0), Qt::DisplayRole).toString(), QString::fromUtf8("Pane Äpp"));
        QCOMPARE(model.categories(), QStringList{"Utility"});
        model.setCategory("Game");
        QCOMPARE(model.rowCount(), 0);
        model.setCategory("Utility");
        QCOMPARE(model.rowCount(), 1);
        model.togglePin("pane-test.desktop");
        QCOMPARE(pane::shell::ApplicationModel{}.pinnedIds(), QStringList{"pane-test.desktop"});
        model.togglePin("pane-test.desktop");
        QVERIFY(pane::shell::ApplicationModel{}.pinnedIds().isEmpty());
        model.toggleFavorite("pane-test.desktop");
        QCOMPARE(model.favorites().size(), 1);
        QCOMPARE(model.favorites()[0].toMap().value("appId").toString(), QString{"pane-test.desktop"});
        QCOMPARE(model.application("pane-test").value("name").toString(), QString::fromUtf8("Pane Äpp"));
        pane::shell::ApplicationModel restored;
        QCOMPARE(restored.favorites().size(), 1);
        model.toggleFavorite("0AD.desktop");
        model.toggleFavorite("도구.desktop");
        QVERIFY(model.moveFavorite("pane-test.desktop", "도구.desktop"));
        QCOMPARE(model.favorites().last().toMap().value("appId").toString(), QString{"pane-test.desktop"});
        pane::shell::ApplicationModel reordered;
        QCOMPARE(reordered.favorites(), model.favorites());
        QVERIFY(model.moveFavorite("pane-test.desktop", "0AD.desktop"));
        QCOMPARE(model.favorites().first().toMap().value("appId").toString(), QString{"pane-test.desktop"});
        QVERIFY(!model.moveFavorite("missing.desktop", "0AD.desktop"));
        QVERIFY(!model.moveFavorite("pane-test.desktop", "missing.desktop"));
        QVERIFY(!model.moveFavorite("pane-test.desktop", "pane-test.desktop"));
        model.toggleFavorite("0AD.desktop");
        model.toggleFavorite("도구.desktop");
        model.toggleFavorite("pane-test.desktop");
        QCOMPARE(model.favorites().size(), 0);
        model.toggleFavorite("missing.desktop");
        QCOMPARE(model.favorites().size(), 0);
        model.setCategory("");
        model.setQuery(QString::fromUtf8("ÄPP"));
        QCOMPARE(model.rowCount(), 1);
        model.setQuery("no match");
        QCOMPARE(model.rowCount(), 0);
        QVERIFY(!model.launch(0));
        model.setQuery("Pane");
        QCOMPARE(model.rowCount(), 1);
        QVERIFY(!model.launch(-1));
        QVERIFY(!model.launch(1));
        QFile installed{directory.filePath("applications/new.desktop")};
        QVERIFY(installed.open(QIODevice::WriteOnly));
        installed.write("[Desktop Entry]\nType=Application\nName=Pane New\nExec=/bin/true\nCategories=Education;\n");
        installed.close();
        QTRY_COMPARE(model.rowCount(), 2);
        QCOMPARE(model.query(), QString("Pane"));
        model.setCategory("Education");
        QCOMPARE(model.rowCount(), 1);
        QVERIFY(installed.remove());
        QTRY_VERIFY(model.category().isEmpty());
        QCOMPARE(model.rowCount(), 1);
        QVERIFY(executable.remove());
        QVERIFY(!model.launch(0));
        QVERIFY(!model.error().isEmpty());
    }
};
QTEST_GUILESS_MAIN(ApplicationModelTest)
#include "ApplicationModelTest.moc"
