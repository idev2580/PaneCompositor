#include "pane/daemon/MonitorId.hpp"

namespace pane::daemon {

QString MonitorId::fromInfo(const QString& connector, const QVariantMap& info) {
	QString name = (info.value(QStringLiteral("make")).toString() + QChar::fromLatin1(' ') +
		info.value(QStringLiteral("model")).toString())
					   .simplified();
	if (name.isEmpty()) {
		name = info.value(QStringLiteral("description")).toString().simplified();
	}
	const QString serial =
		info.value(QStringLiteral("serial")).toString().simplified();
	return QStringLiteral("mon:") + connector + QChar::fromLatin1('|') + name +
		QChar::fromLatin1('|') + serial;
}

bool MonitorId::isMonitorId(const QString& value) {
	return value.startsWith(QStringLiteral("mon:"));
}

} // namespace pane::daemon
