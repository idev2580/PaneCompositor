#pragma once
#include <QAbstractListModel>
#include <QString>
#include <gio/gio.h>
#include <memory>
#include <vector>

namespace pane::shell {

// GIO handles desktop entry visibility, activation and Exec field expansion.
class ApplicationModel final : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
public:
    explicit ApplicationModel(QObject* parent = nullptr);
    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    QString query() const { return query_; }
    QString error() const { return error_; }
    void setQuery(const QString& query);
    Q_INVOKABLE bool launch(int row);
Q_SIGNALS:
    void queryChanged();
    void errorChanged();
private:
    struct Unref { void operator()(GAppInfo* app) const { g_object_unref(app); } };
    struct Entry {
        std::unique_ptr<GAppInfo, Unref> app;
        QString name;
        QString searchable;
        QString iconName;
        QString iconSource;
    };
    void filter();
    std::vector<Entry> entries_;
    std::vector<std::size_t> filtered_;
    QString query_;
    QString error_;
};
} // namespace pane::shell
