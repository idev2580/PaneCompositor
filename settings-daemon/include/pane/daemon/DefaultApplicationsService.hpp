// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <functional>

#include <QDBusContext>
#include <QObject>
#include <QThreadPool>
#include <QVariantMap>

namespace pane::daemon {

class DefaultApplicationsService : public QObject, protected QDBusContext {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.pane.Settings.DefaultApplications")

public:
	explicit DefaultApplicationsService(QObject* parent = nullptr);

public slots:
	QVariantMap GetApplications();
	QVariantMap GetDefaults(const QStringList& types);
	QVariantMap SetDefault(const QStringList& types, const QString& id);

private:
	QVariantMap dispatch(std::function<QVariantMap()> task);
	QThreadPool worker_;
};

} // namespace pane::daemon
