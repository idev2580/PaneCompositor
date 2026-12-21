// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/DefaultApplicationsService.hpp"
#include "pane/daemon/ApplicationCatalog.hpp"

#include <algorithm>
#include <utility>

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDir>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

namespace pane::daemon {
namespace {

bool validTypes(const QStringList& types) {
	static const QRegularExpression mime{"^[a-zA-Z0-9][a-zA-Z0-9.+_-]*/[a-zA-Z0-9][a-zA-Z0-9.+_-]*$"};
	return !types.isEmpty() && types.size() <= 32 &&
		std::all_of(types.begin(), types.end(), [](const QString& type) {
			return mime.match(type).hasMatch();
		});
}

bool runMime(const QStringList& args, QString* output = nullptr) {
	QProcess command;
	command.start("xdg-mime", args);
	if (!command.waitForFinished(5000) || command.exitStatus() != QProcess::NormalExit ||
		command.exitCode() != 0) {
		qWarning() << "xdg-mime failed" << args << command.errorString() << command.readAllStandardError();
		return false;
	}
	if (output) *output = QString::fromUtf8(command.readAllStandardOutput()).trimmed();
	return true;
}

QVariantMap defaults(const QStringList& types) {
	QVariantMap result;
	for (const QString& type : types) {
		QString id;
		if (!runMime({"query", "default", type}, &id)) break;
		result.insert(type, id);
	}
	return result;
}

} // namespace

DefaultApplicationsService::DefaultApplicationsService(QObject* parent) : QObject{parent} {
	// Serialize updates to mimeapps.list without blocking the daemon's event loop.
	worker_.setMaxThreadCount(1);
}

QVariantMap DefaultApplicationsService::dispatch(std::function<QVariantMap()> task) {
	if (!calledFromDBus()) return task();
	setDelayedReply(true);
	worker_.start([bus = connection(), request = message(), task = std::move(task)] {
		bus.send(request.createReply(QVariant::fromValue(task())));
	});
	return {};
}

QVariantMap DefaultApplicationsService::GetApplications() {
	return dispatch(applicationCatalog);
}

QVariantMap DefaultApplicationsService::GetDefaults(const QStringList& types) {
	if (!validTypes(types)) return {};
	return dispatch([types] { return defaults(types); });
}

QVariantMap DefaultApplicationsService::SetDefault(const QStringList& types, const QString& id) {
	if (!validTypes(types)) return {};
	return dispatch([types, id]() -> QVariantMap {
		const auto supported = applicationCatalog().value(id).toMap().value("types").toStringList();
		for (const QString& type : types) {
			if (!supported.contains(type)) return {};
		}
		if (!QDir{}.mkpath(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation))) return {};
		// A more specific desktop override may still win. Return the effective IDs.
		const bool saved = runMime(QStringList{"default", id} + types);
		return {{"saved", saved}, {"defaults", defaults(types)}};
	});
}

} // namespace pane::daemon
