// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QAbstractListModel>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <gio/gio.h>
#include <memory>
#include <vector>

namespace pane::shell {

// GIO handles desktop entry visibility, activation and Exec field expansion.
class ApplicationModel final : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString category READ category WRITE setCategory NOTIFY categoryChanged)
    Q_PROPERTY(QStringList categories READ categories NOTIFY categoriesChanged)
    Q_PROPERTY(QStringList pinnedIds READ pinnedIds NOTIFY pinnedIdsChanged)
    Q_PROPERTY(QVariantList favorites READ favorites NOTIFY favoritesChanged)
public:
    explicit ApplicationModel(QObject* parent = nullptr);
    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    QString query() const { return query_; }
    QString error() const { return error_; }
    void setQuery(const QString& query);
    Q_INVOKABLE bool launch(int row);
    Q_INVOKABLE QVariantList desktopActions(const QString& id) const;
    Q_INVOKABLE bool launchAction(const QString& id, const QString& action);
    Q_INVOKABLE bool launchId(const QString& id);
    QStringList pinnedIds() const;
    Q_INVOKABLE void togglePin(const QString& id);
    Q_INVOKABLE void toggleFavorite(const QString& id);
    Q_INVOKABLE bool moveFavorite(const QString& id, const QString& targetId);
    Q_INVOKABLE QVariantMap application(const QString& id) const;
    QString category() const { return category_; }
    void setCategory(const QString& category);
    QStringList categories() const { return categories_; }
    QVariantList favorites() const;
Q_SIGNALS:
    void queryChanged();
    void errorChanged();
    void categoriesChanged();
    void categoryChanged();
    void pinnedIdsChanged();
    void favoritesChanged();
private:
    struct Unref { void operator()(GAppInfo* app) const { g_object_unref(app); } };
    struct Entry {
        std::unique_ptr<GAppInfo, Unref> app;
        QString id;
        QString name;
        QString searchable;
        QString description;
        QString section;
        QString iconName;
        QString iconSource;
        QStringList categories;
        // StartupWMClass: the X11 WM_CLASS of the app's windows, when it
        // does not match the desktop file name.
        QString startupWmClass;
    };
    void reload();
    void rebuildRows();
    void filter();
    bool launchEntry(const Entry& entry);
    QVariantMap entryData(const Entry& entry) const;
    std::vector<Entry> entries_;
    std::vector<std::size_t> filtered_;
    QString query_;
    QString error_;
    QString category_;
    QStringList categories_;
    QStringList pinnedIds_;
    QStringList favoriteIds_;
};
} // namespace pane::shell
