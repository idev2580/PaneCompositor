#include "pane/shell/ApplicationModel.hpp"
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest/QtTest>

class ApplicationModelTest final : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void desktopEntries() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        // Keep GIO discovery isolated from the user's installed applications.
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
                    "Icon=utilities-terminal\n");
        entry.write("Exec=" + executable.fileName().toUtf8() + "\n");
        entry.close();
        pane::shell::ApplicationModel model;
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0), Qt::DisplayRole).toString(), QString::fromUtf8("Pane Äpp"));
        model.setQuery(QString::fromUtf8("ÄPP"));
        QCOMPARE(model.rowCount(), 1);
        model.setQuery("no match");
        QCOMPARE(model.rowCount(), 0);
        QVERIFY(!model.launch(0));
        model.setQuery("");
        QCOMPARE(model.rowCount(), 1);
        QVERIFY(!model.launch(-1));
        QVERIFY(!model.launch(1));
        QVERIFY(executable.remove());
        QVERIFY(!model.launch(0));
        QVERIFY(!model.error().isEmpty());
    }
};
QTEST_GUILESS_MAIN(ApplicationModelTest)
#include "ApplicationModelTest.moc"
