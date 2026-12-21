// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/CompositorConfigKeys.hpp"

namespace pane::daemon {

const QStringList& CompositorConfigKeys::known() {
	static const QStringList keys{QStringLiteral("width"),
		QStringLiteral("height"), QStringLiteral("refresh"),
		QStringLiteral("scale"), QStringLiteral("transform"),
		QStringLiteral("x"), QStringLiteral("y"), QStringLiteral("enabled")};
	return keys;
}

QVariantMap CompositorConfigKeys::filter(const QVariantMap& config,
	QStringList* dropped) {
	QVariantMap result;
	for (auto it = config.cbegin(); it != config.cend(); ++it) {
		if (known().contains(it.key())) {
			result.insert(it.key(), it.value());
		} else if (dropped) {
			dropped->append(it.key());
		}
	}
	return result;
}

} // namespace pane::daemon
