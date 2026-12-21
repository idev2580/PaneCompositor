// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QAbstractListModel>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
namespace pane::shell {
// List model of QVariantMap rows identified by one key field (for
// example "ssid" or "address"). setRows() compares the new list with the
// current one and only inserts, removes, moves or changes the rows that
// differ, so QML views keep the delegates of unchanged rows. A plain
// QVariantList property would make the view rebuild every delegate on
// each update.
//
// The model has one role, "row", holding the whole map. Per the Qt
// documentation a model with a single named role also provides that
// role's data as modelData, so delegates read the same modelData as with
// a JavaScript array model.
class KeyedListModel final : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    // Grows on every setRows(), for QML bindings that look rows up by key.
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)
public:
    explicit KeyedListModel(const QString& keyField, QObject* parent = nullptr);
    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    void setRows(const QVariantList& rows);
    const QList<QVariantMap>& rows() const { return rows_; }
    int revision() const { return revision_; }
    // Row index of the row whose key field is key, or -1.
    Q_INVOKABLE int indexOf(const QString& key) const { return indexOfKey(key, 0); }
Q_SIGNALS:
    void countChanged();
    void revisionChanged();
private:
    QString key(const QVariantMap& row) const;
    int indexOfKey(const QString& key, int from) const;
    QString keyField_;
    QList<QVariantMap> rows_;
    int revision_{0};
};
}
