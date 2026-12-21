// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/NetworkOrder.hpp"

#include <algorithm>

namespace pane::daemon {
namespace {

int group(const QVariantMap& network) {
	if (network.value(QStringLiteral("active")).toBool()) {
		return 0;
	}
	return network.value(QStringLiteral("known")).toBool() ? 1 : 2;
}

} // namespace

void sortNetworks(QList<QVariantMap>& networks) {
	std::stable_sort(networks.begin(), networks.end(),
		[](const QVariantMap& left, const QVariantMap& right) {
			const int leftGroup = group(left);
			const int rightGroup = group(right);
			if (leftGroup != rightGroup) {
				return leftGroup < rightGroup;
			}
			return QString::compare(left.value(QStringLiteral("ssid")).toString(),
					   right.value(QStringLiteral("ssid")).toString(),
					   Qt::CaseInsensitive) < 0;
		});
}

} // namespace pane::daemon
