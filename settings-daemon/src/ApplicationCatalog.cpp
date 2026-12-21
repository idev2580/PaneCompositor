// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/ApplicationCatalog.hpp"

#include <QDir>
#include <QDirListing>
#include <QFile>
#include <QLocale>
#include <QSet>
#include <QStandardPaths>

namespace pane::daemon {
namespace {

// Desktop entry lists use semicolons, which QSettings treats as INI comments.
QVariantMap readApplication(const QString& path) {
	QFile file{path};
	if (!file.open(QIODevice::ReadOnly)) return {};

	QHash<QString, QString> fields;
	bool inEntry = false;
	while (!file.atEnd()) {
		const QString line = QString::fromUtf8(file.readLine()).trimmed();
		if (line.startsWith('[')) {
			if (inEntry) break;
			inEntry = line == "[Desktop Entry]";
			continue;
		}
		if (!inEntry || line.startsWith('#')) continue;
		const auto separator = line.indexOf('=');
		if (separator > 0) {
			fields.insert(line.left(separator).trimmed(), line.mid(separator + 1).trimmed());
		}
	}
	if (fields.value("Type") != "Application" || fields.value("Hidden") == "true" ||
		fields.value("MimeType").isEmpty() ||
		(fields.value("Exec").isEmpty() && fields.value("DBusActivatable") != "true")) {
		return {};
	}
	const QString executable = fields.value("TryExec");
	if (!executable.isEmpty() && QStandardPaths::findExecutable(executable).isEmpty()) return {};

	// NoDisplay entries can still be file handlers (e.g. Okular's PDF entry).
	const QString locale = QLocale::system().name();
	const QString name = fields.value("Name[" + locale + "]",
		fields.value("Name[" + locale.section('_', 0, 0) + "]", fields.value("Name")));
	if (name.isEmpty()) return {};
	return {{"name", name}, {"types", fields.value("MimeType").split(';', Qt::SkipEmptyParts)}};
}

} // namespace

QVariantMap applicationCatalog() {
	QVariantMap apps;
	QSet<QString> seen;
	using Flag = QDirListing::IteratorFlag;
	for (const QString& path : QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation)) {
		const QDir directory{path};
		for (const auto& file : QDirListing{path, {"*.desktop"}, Flag::Recursive | Flag::FilesOnly}) {
			const QString id = directory.relativeFilePath(file.filePath()).replace('/', '-');
			if (seen.contains(id) || id.startsWith('-')) continue;
			seen.insert(id);
			const auto app = readApplication(file.filePath());
			if (!app.isEmpty()) apps.insert(id, app);
		}
	}
	return apps;
}

} // namespace pane::daemon
