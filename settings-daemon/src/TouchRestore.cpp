#include "pane/daemon/TouchRestore.hpp"

#include <QSet>

namespace pane::daemon {

QStringList filterPresentTouch(
	const QStringList& stored, const QStringList& liveIds) {
	const QSet<QString> live{liveIds.begin(), liveIds.end()};
	QStringList kept;
	for (const QString& id : stored) {
		if (live.contains(id)) {
			kept.append(id);
		}
	}
	return kept;
}

} // namespace pane::daemon
