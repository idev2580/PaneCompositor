#pragma once

#include <QStringList>

namespace pane::daemon {

// Keeps stored touch device IDs that still exist on the compositor side.
// Both lists hold opaque touch IDs (never device names): a name must not
// match an ID, so assignments referencing disconnected devices are
// dropped instead of being pushed as unknown entries.
[[nodiscard]] QStringList filterPresentTouch(
	const QStringList& stored, const QStringList& liveIds);

} // namespace pane::daemon
