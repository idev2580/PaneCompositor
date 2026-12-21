// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/KeyedListModel.hpp"
#include <QSet>
namespace pane::shell {
namespace {
constexpr int rowRole = Qt::UserRole + 1;
}
KeyedListModel::KeyedListModel(const QString& keyField, QObject* parent)
    : QAbstractListModel{parent}, keyField_{keyField} {}
int KeyedListModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(rows_.size());
}
QVariant KeyedListModel::data(const QModelIndex& index, int role) const {
    if (!checkIndex(index, CheckIndexOption::IndexIsValid) || role != rowRole) return {};
    return rows_.at(index.row());
}
QHash<int, QByteArray> KeyedListModel::roleNames() const {
    return {{rowRole, QByteArrayLiteral("row")}};
}
QString KeyedListModel::key(const QVariantMap& row) const {
    return row.value(keyField_).toString();
}
int KeyedListModel::indexOfKey(const QString& wanted, int from) const {
    for (int i = from; i < rows_.size(); ++i) {
        if (key(rows_.at(i)) == wanted) return i;
    }
    return -1;
}
void KeyedListModel::setRows(const QVariantList& rows) {
    const int oldCount = static_cast<int>(rows_.size());
    // Incoming rows, with duplicate keys dropped (first one wins).
    QList<QVariantMap> next;
    QSet<QString> nextKeys;
    for (const QVariant& value : rows) {
        const QVariantMap row = value.toMap();
        const QString rowKey = key(row);
        if (nextKeys.contains(rowKey)) continue;
        nextKeys.insert(rowKey);
        next.append(row);
    }
    // 1. Remove rows whose key is gone.
    for (int i = static_cast<int>(rows_.size()) - 1; i >= 0; --i) {
        if (!nextKeys.contains(key(rows_.at(i)))) {
            beginRemoveRows({}, i, i);
            rows_.removeAt(i);
            endRemoveRows();
        }
    }
    // 2. Walk the new order: move or insert each row into place, then
    //    report a data change if its values differ.
    for (int i = 0; i < next.size(); ++i) {
        const QVariantMap& row = next.at(i);
        const int found = indexOfKey(key(row), i);
        if (found < 0) {
            beginInsertRows({}, i, i);
            rows_.insert(i, row);
            endInsertRows();
            continue;
        }
        if (found != i) {
            beginMoveRows({}, found, found, {}, i);
            rows_.move(found, i);
            endMoveRows();
        }
        if (rows_.at(i) != row) {
            rows_[i] = row;
            const QModelIndex changed = index(i);
            Q_EMIT dataChanged(changed, changed, {rowRole});
        }
    }
    if (rows_.size() != oldCount) Q_EMIT countChanged();
    ++revision_;
    Q_EMIT revisionChanged();
}
}
