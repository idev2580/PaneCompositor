#include "pane/shell/ApplicationModel.hpp"
#include <algorithm>

namespace pane::shell {
ApplicationModel::ApplicationModel(QObject* parent) : QAbstractListModel{parent} {
    GList* apps = g_app_info_get_all();
    for (GList* item = apps; item; item = item->next) {
        auto* app = G_APP_INFO(item->data);
        if (!g_app_info_should_show(app)) {
            g_object_unref(app);
            continue;
        }
        const QString name = QString::fromUtf8(g_app_info_get_display_name(app));
        QString iconName;
        QString iconSource;
        if (GIcon* icon = g_app_info_get_icon(app)) {
            if (G_IS_THEMED_ICON(icon)) {
                const char* const* names = g_themed_icon_get_names(G_THEMED_ICON(icon));
                if (names && *names) iconName = QString::fromUtf8(*names);
            } else if (G_IS_FILE_ICON(icon)) {
                char* uri = g_file_get_uri(g_file_icon_get_file(G_FILE_ICON(icon)));
                iconSource = QString::fromUtf8(uri);
                g_free(uri);
            }
        }
        entries_.push_back({std::unique_ptr<GAppInfo, Unref>{app}, name,
            name.toCaseFolded(), iconName, iconSource});
    }
    g_list_free(apps);
    std::sort(entries_.begin(), entries_.end(), [](const Entry& a, const Entry& b) {
        return a.searchable < b.searchable;
    });
    filter();
}
int ApplicationModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(filtered_.size());
}
QVariant ApplicationModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount()) return {};
    const auto& entry = entries_[filtered_[static_cast<std::size_t>(index.row())]];
    switch (role) {
    case Qt::DisplayRole: return entry.name;
    case Qt::UserRole: return entry.iconName;
    case Qt::UserRole + 1: return entry.iconSource;
    default: break;
    }
    return {};
}
QHash<int, QByteArray> ApplicationModel::roleNames() const {
    return {{Qt::DisplayRole, "name"}, {Qt::UserRole, "iconName"},
        {Qt::UserRole + 1, "iconSource"}};
}
void ApplicationModel::setQuery(const QString& query) {
    if (query_ == query) return;
    query_ = query;
    filter();
    Q_EMIT queryChanged();
}
void ApplicationModel::filter() {
    beginResetModel();
    filtered_.clear();
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].searchable.contains(query_.toCaseFolded())) filtered_.push_back(i);
    }
    endResetModel();
}
bool ApplicationModel::launch(int row) {
    if (row < 0 || row >= rowCount()) return false;
    GError* error = nullptr;
    const bool launched = g_app_info_launch(entries_[filtered_[static_cast<std::size_t>(row)]].app.get(),
        nullptr, nullptr, &error);
    error_ = error ? QString::fromUtf8(error->message) : QString{};
    if (error) g_error_free(error);
    Q_EMIT errorChanged();
    return launched;
}
} // namespace pane::shell
