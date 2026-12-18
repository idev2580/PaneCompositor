#include "pane/daemon/OutputKind.hpp"

#include <QStringList>

namespace pane::daemon {

bool OutputKind::isInternalConnector(const QString& name) {
	// Connector names are "<type>-<index>"; only the type prefix matters.
	static const QStringList internalTypes{QStringLiteral("eDP"),
		QStringLiteral("LVDS"), QStringLiteral("DSI")};
	const QString type = name.section(QLatin1Char('-'), 0, 0);
	return name.contains(QLatin1Char('-')) && internalTypes.contains(type);
}

} // namespace pane::daemon
