// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/VirtualKeyboardCatalog.hpp"

#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QStandardPaths>

#include <glib.h>

#include <algorithm>

namespace pane::daemon {

QStringList VirtualKeyboardCatalog::defaultDirectories() {
	return QStandardPaths::standardLocations(
		QStandardPaths::ApplicationsLocation);
}

QList<QVariantMap> VirtualKeyboardCatalog::list(
	const QStringList& directories) {
	QList<QVariantMap> entries;
	QSet<QString> seenFileNames;

	for (const QString& dirPath : directories) {
		const QDir dir{dirPath};
		if (!dir.exists()) {
			continue;
		}
		const QFileInfoList files = dir.entryInfoList(
			QStringList{QStringLiteral("*.desktop")},
			QDir::Files | QDir::Readable, QDir::Name);
		for (const QFileInfo& info : files) {
			const QString fileName = info.fileName();
			if (seenFileNames.contains(fileName)) {
				continue;
			}
			const QByteArray pathBytes =
				info.absoluteFilePath().toUtf8();
			GKeyFile* keyFile = g_key_file_new();
			if (!keyFile) {
				continue;
			}
			if (!g_key_file_load_from_file(
					keyFile, pathBytes.constData(), G_KEY_FILE_NONE, nullptr)) {
				g_key_file_unref(keyFile);
				continue;
			}
			seenFileNames.insert(fileName);

			const bool hidden = g_key_file_get_boolean(keyFile,
				G_KEY_FILE_DESKTOP_GROUP, G_KEY_FILE_DESKTOP_KEY_HIDDEN,
				nullptr);
			const bool virtualKeyboard = g_key_file_get_boolean(keyFile,
				G_KEY_FILE_DESKTOP_GROUP, "X-KDE-Wayland-VirtualKeyboard",
				nullptr);
			if (hidden || !virtualKeyboard) {
				g_key_file_unref(keyFile);
				continue;
			}

			char* execValue = g_key_file_get_string(keyFile,
				G_KEY_FILE_DESKTOP_GROUP, G_KEY_FILE_DESKTOP_KEY_EXEC, nullptr);
			const bool hasExec = execValue && *execValue != '\0';
			g_free(execValue);
			if (!hasExec) {
				g_key_file_unref(keyFile);
				continue;
			}

			char* rawName = g_key_file_get_locale_string(keyFile,
				G_KEY_FILE_DESKTOP_GROUP, G_KEY_FILE_DESKTOP_KEY_NAME, nullptr,
				nullptr);
			QString displayName = rawName && *rawName != '\0'
				? QString::fromUtf8(rawName)
				: info.completeBaseName();
			g_free(rawName);
			g_key_file_unref(keyFile);

			entries.append(QVariantMap{
				{QStringLiteral("id"), info.absoluteFilePath()},
				{QStringLiteral("name"), displayName},
			});
		}
	}

	std::sort(entries.begin(), entries.end(),
		[](const QVariantMap& a, const QVariantMap& b) {
			const int cmp = QString::compare(
				a.value(QStringLiteral("name")).toString(),
				b.value(QStringLiteral("name")).toString(),
				Qt::CaseInsensitive);
			if (cmp != 0) {
				return cmp < 0;
			}
			return a.value(QStringLiteral("id")).toString() <
				b.value(QStringLiteral("id")).toString();
		});
	return entries;
}

} // namespace pane::daemon
