// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/ApplicationModel.hpp"
#include "pane/shell/ApplicationSection.hpp"
#include <QCollator>
#include <algorithm>
#include <gio/gdesktopappinfo.h>
#include <QSettings>
#include <QDir>
#include <QFileSystemWatcher>
#include <QStandardPaths>
#include <QTimer>

namespace pane::shell {
ApplicationModel::ApplicationModel(QObject* parent) : QAbstractListModel{parent} {
    pinnedIds_ = QSettings{}.value(QStringLiteral("taskbar/pinned")).toStringList();
    favoriteIds_ = QSettings{}.value(QStringLiteral("launcher/favorites")).toStringList();
    auto* watcher = new QFileSystemWatcher(this);
    auto* debounce = new QTimer(this);
    debounce->setSingleShot(true);
    // A first local install may create the applications directory itself.
    const auto watchDirectories = [watcher] {
        QStringList paths;
        for (const auto& path : QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation)) {
            QDir dir(path);
            while (!dir.exists() && !dir.isRoot()) dir.setPath(QDir::cleanPath(dir.path() + "/.."));
            if (!paths.contains(dir.path())) paths.append(dir.path());
        }
        for (const auto& path : watcher->directories())
            if (!paths.contains(path)) watcher->removePath(path);
        for (const auto& path : paths)
            if (!watcher->directories().contains(path)) watcher->addPath(path);
    };
    connect(watcher, &QFileSystemWatcher::directoryChanged, this,
        [debounce] { debounce->start(250); });
    connect(debounce, &QTimer::timeout, this, [this, watchDirectories] {
        watchDirectories();
        reload();
    });
    watchDirectories();
    reload();
}
void ApplicationModel::reload() {
    beginResetModel();
    entries_.clear();
    categories_.clear();
    GList* apps = g_app_info_get_all();
    for (GList* item = apps; item; item = item->next) {
        auto* app = G_APP_INFO(item->data);
        if (!g_app_info_should_show(app)) {
            g_object_unref(app);
            continue;
        }
        const QString name = QString::fromUtf8(g_app_info_get_display_name(app));
        const QString description = QString::fromUtf8(g_app_info_get_description(app));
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
        QStringList categories;
        QString startupWmClass;
        if (G_IS_DESKTOP_APP_INFO(app)) {
            const char* value = g_desktop_app_info_get_categories(G_DESKTOP_APP_INFO(app));
            if (value) categories = QString::fromUtf8(value).split(';', Qt::SkipEmptyParts);
            const char* wmClass =
                g_desktop_app_info_get_startup_wm_class(G_DESKTOP_APP_INFO(app));
            if (wmClass) startupWmClass = QString::fromUtf8(wmClass);
        }
        // Use the freedesktop main categories, rather than exposing technical
        // subcategories such as GTK or Qt in the launcher selector.
        static const QStringList mainCategories = {"AudioVideo", "Development", "Education",
            "Game", "Graphics", "Network", "Office", "Science", "Settings", "System", "Utility"};
        QStringList visibleCategories;
        for (const auto& category : mainCategories) {
            if (categories.contains(category)) {
                visibleCategories.push_back(category);
                if (!categories_.contains(category)) categories_.push_back(category);
            }
        }
        entries_.push_back({std::unique_ptr<GAppInfo, Unref>{app},
            QString::fromUtf8(g_app_info_get_id(app)), name,
            (name + " " + description).toCaseFolded(), description, applicationSection(name),
            iconName, iconSource, visibleCategories, startupWmClass});
    }
    g_list_free(apps);
    QCollator collator;
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    collator.setNumericMode(true);
    std::sort(entries_.begin(), entries_.end(), [&collator](const Entry& a, const Entry& b) {
        if (a.section != b.section) {
            if (a.section == "#") return true;
            if (b.section == "#") return false;
            const int order = collator.compare(a.section, b.section);
            return order != 0 ? order < 0 : a.section < b.section;
        }
        const int order = collator.compare(a.name, b.name);
        return order != 0 ? order < 0 : a.id < b.id;
    });
    categories_.sort();
    const bool removed = !category_.isEmpty() && !categories_.contains(category_);
    if (removed) category_.clear();
    rebuildRows();
    endResetModel();
    if (removed) Q_EMIT categoryChanged();
    Q_EMIT categoriesChanged();
    Q_EMIT pinnedIdsChanged();
    Q_EMIT favoritesChanged();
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
    case Qt::UserRole + 2: return entry.id;
    case Qt::UserRole + 3: return favoriteIds_.contains(entry.id);
    case Qt::UserRole + 4: return entry.description;
    case Qt::UserRole + 5: return entry.section;
    default: break;
    }
    return {};
}
QHash<int, QByteArray> ApplicationModel::roleNames() const {
    return {{Qt::DisplayRole, "name"}, {Qt::UserRole, "iconName"},
        {Qt::UserRole + 1, "iconSource"}, {Qt::UserRole + 2, "appId"},
        {Qt::UserRole + 3, "favorite"}, {Qt::UserRole + 4, "description"},
        {Qt::UserRole + 5, "section"}};
}
void ApplicationModel::setQuery(const QString& query) {
    if (query_ == query) return;
    query_ = query;
    filter();
    Q_EMIT queryChanged();
}
void ApplicationModel::filter() {
    beginResetModel();
    rebuildRows();
    endResetModel();
}
void ApplicationModel::rebuildRows() {
    filtered_.clear();
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].searchable.contains(query_.toCaseFolded()) &&
            (category_.isEmpty() || entries_[i].categories.contains(category_))) filtered_.push_back(i);
    }
}
bool ApplicationModel::launch(int row) {
    if (row < 0 || row >= rowCount()) return false;
    return launchEntry(entries_[filtered_[static_cast<std::size_t>(row)]]);
}
bool ApplicationModel::launchEntry(const Entry& entry) {
    GError* error = nullptr;
    const bool launched = g_app_info_launch(entry.app.get(),
        nullptr, nullptr, &error);
    error_ = error ? QString::fromUtf8(error->message) : QString{};
    if (error) g_error_free(error);
    Q_EMIT errorChanged();
    return launched;
}
void ApplicationModel::setCategory(const QString& category) {
    if (category_ == category) return;
    category_ = category;
    filter();
    Q_EMIT categoryChanged();
}
QVariantMap ApplicationModel::entryData(const Entry& entry) const {
    return {{"appId", entry.id}, {"name", entry.name}, {"iconName", entry.iconName},
        {"iconSource", entry.iconSource}, {"favorite", favoriteIds_.contains(entry.id)},
        {"description", entry.description}, {"section", entry.section}};
}
QStringList ApplicationModel::pinnedIds() const {
    QStringList result;
    for (const auto& id : pinnedIds_) {
        for (const auto& entry : entries_) if (entry.id == id) result.append(id);
    }
    return result;
}
void ApplicationModel::togglePin(const QString& id) {
    if (!pinnedIds_.removeAll(id)) pinnedIds_.append(id);
    QSettings{}.setValue(QStringLiteral("taskbar/pinned"), pinnedIds_);
    Q_EMIT pinnedIdsChanged();
}
QVariantList ApplicationModel::favorites() const {
    QVariantList result;
    for (const auto& id : favoriteIds_) {
        for (const auto& entry : entries_) if (entry.id == id) result.push_back(entryData(entry));
    }
    return result;
}
QVariantMap ApplicationModel::application(const QString& id) const {
    for (const auto& entry : entries_) {
        if (entry.id.compare(id, Qt::CaseInsensitive) == 0 ||
            entry.id.compare(id + ".desktop", Qt::CaseInsensitive) == 0) return entryData(entry);
    }
    if (id.isEmpty()) return {{"appId", id}, {"name", tr("Application")},
        {"iconName", "application-x-executable"}, {"iconSource", ""}};
    // X11 windows report their WM_CLASS as the app ID (docs/design/Xwayland.md
    // X2), which often differs from the desktop file name: match the
    // desktop file's StartupWMClass, then a reverse-DNS name ending in it
    // (WM_CLASS "kcalc" -> org.kde.kcalc.desktop).
    for (const auto& entry : entries_) {
        if (!entry.startupWmClass.isEmpty() &&
            entry.startupWmClass.compare(id, Qt::CaseInsensitive) == 0) return entryData(entry);
    }
    const QString suffix = QLatin1Char('.') + id + QStringLiteral(".desktop");
    for (const auto& entry : entries_) {
        if (entry.id.endsWith(suffix, Qt::CaseInsensitive)) return entryData(entry);
    }
    return {{"appId", id}, {"name", id.isEmpty() ? tr("Application") : id},
        {"iconName", "application-x-executable"}, {"iconSource", ""}};
}
QVariantList ApplicationModel::desktopActions(const QString& id) const {
    QVariantList result;
    for (const auto& entry : entries_) {
        if (entry.id != id || !G_IS_DESKTOP_APP_INFO(entry.app.get())) continue;
        auto* info = G_DESKTOP_APP_INFO(entry.app.get());
        for (auto actions = g_desktop_app_info_list_actions(info); *actions; ++actions) {
            auto* name = g_desktop_app_info_get_action_name(info, *actions);
            result.append(QVariantMap{{"key", QString::fromUtf8(*actions)}, {"name", QString::fromUtf8(name)}});
            g_free(name);
        }
        break;
    }
    return result;
}

bool ApplicationModel::launchAction(const QString& id, const QString& action) {
    for (const auto& entry : entries_) {
        if (entry.id != id || !G_IS_DESKTOP_APP_INFO(entry.app.get())) continue;
        auto* info = G_DESKTOP_APP_INFO(entry.app.get());
        for (auto actions = g_desktop_app_info_list_actions(info); *actions; ++actions) {
            if (QString::fromUtf8(*actions) != action) continue;
            g_desktop_app_info_launch_action(info, *actions, nullptr);
            error_.clear();
            Q_EMIT errorChanged();
            return true;
        }
    }
    return false;
}

bool ApplicationModel::launchId(const QString& id) {
    for (const auto& entry : entries_) if (entry.id == id) return launchEntry(entry);
    return false;
}
bool ApplicationModel::moveFavorite(const QString& id, const QString& targetId) {
    const auto from = favoriteIds_.indexOf(id);
    const auto to = favoriteIds_.indexOf(targetId);
    if (from < 0 || to < 0 || from == to) return false;
    favoriteIds_.move(from, to);
    QSettings{}.setValue(QStringLiteral("launcher/favorites"), favoriteIds_);
    Q_EMIT favoritesChanged();
    return true;
}
void ApplicationModel::toggleFavorite(const QString& id) {
    const bool exists = std::any_of(entries_.begin(), entries_.end(),
        [&id](const Entry& entry) { return entry.id == id; });
    if (!exists) return;
    if (favoriteIds_.contains(id)) favoriteIds_.removeAll(id);
    else favoriteIds_.push_back(id);
    QSettings{}.setValue(QStringLiteral("launcher/favorites"), favoriteIds_);
    if (rowCount() > 0) Q_EMIT dataChanged(index(0), index(rowCount() - 1), {Qt::UserRole + 3});
    Q_EMIT favoritesChanged();
}
} // namespace pane::shell
