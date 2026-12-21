// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/KeyedListModel.hpp"
#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QtTest>
using pane::shell::KeyedListModel;
namespace {
QVariantMap net(const QString& ssid, int strength) {
    return {{QStringLiteral("ssid"), ssid}, {QStringLiteral("strength"), strength}};
}
QStringList keys(const KeyedListModel& model) {
    QStringList result;
    for (const QVariantMap& row : model.rows()) result.append(row.value(QStringLiteral("ssid")).toString());
    return result;
}
}
class KeyedListModelTest : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void sameRowsChangeNothing();
    void changedValueOnlyEmitsDataChanged();
    void insertsRemovesAndMoves();
    void dropsDuplicateKeys();
};
void KeyedListModelTest::sameRowsChangeNothing() {
    KeyedListModel model{QStringLiteral("ssid")};
    QAbstractItemModelTester tester{&model, QAbstractItemModelTester::FailureReportingMode::QtTest};
    model.setRows({net("A", 10), net("B", 20)});
    QSignalSpy reset{&model, &QAbstractItemModel::modelReset};
    QSignalSpy removed{&model, &QAbstractItemModel::rowsRemoved};
    QSignalSpy inserted{&model, &QAbstractItemModel::rowsInserted};
    QSignalSpy changed{&model, &QAbstractItemModel::dataChanged};
    model.setRows({net("A", 10), net("B", 20)});
    QCOMPARE(reset.count() + removed.count() + inserted.count() + changed.count(), 0);
}
void KeyedListModelTest::changedValueOnlyEmitsDataChanged() {
    KeyedListModel model{QStringLiteral("ssid")};
    QAbstractItemModelTester tester{&model, QAbstractItemModelTester::FailureReportingMode::QtTest};
    model.setRows({net("A", 10), net("B", 20)});
    QSignalSpy removed{&model, &QAbstractItemModel::rowsRemoved};
    QSignalSpy inserted{&model, &QAbstractItemModel::rowsInserted};
    QSignalSpy changed{&model, &QAbstractItemModel::dataChanged};
    model.setRows({net("A", 10), net("B", 25)});
    QCOMPARE(removed.count(), 0);
    QCOMPARE(inserted.count(), 0);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(changed.first().at(0).toModelIndex().row(), 1);
    QCOMPARE(model.data(model.index(1), Qt::UserRole + 1).toMap().value(QStringLiteral("strength")).toInt(), 25);
}
void KeyedListModelTest::insertsRemovesAndMoves() {
    KeyedListModel model{QStringLiteral("ssid")};
    QAbstractItemModelTester tester{&model, QAbstractItemModelTester::FailureReportingMode::QtTest};
    QSignalSpy count{&model, &KeyedListModel::countChanged};
    model.setRows({net("A", 1), net("B", 2), net("C", 3)});
    QCOMPARE(count.count(), 1);
    QSignalSpy moved{&model, &QAbstractItemModel::rowsMoved};
    model.setRows({net("C", 3), net("D", 4), net("A", 1)});
    QCOMPARE(keys(model), (QStringList{"C", "D", "A"}));
    QVERIFY(moved.count() >= 1);
    QCOMPARE(model.rowCount(), 3);
    model.setRows({});
    QCOMPARE(model.rowCount(), 0);
}
void KeyedListModelTest::dropsDuplicateKeys() {
    KeyedListModel model{QStringLiteral("ssid")};
    model.setRows({net("A", 1), net("A", 2)});
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.rows().first().value(QStringLiteral("strength")).toInt(), 1);
}
QTEST_MAIN(KeyedListModelTest)
#include "KeyedListModelTest.moc"
