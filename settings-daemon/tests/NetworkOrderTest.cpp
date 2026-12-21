// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/NetworkOrder.hpp"

#include <QtTest>

using pane::daemon::sortNetworks;

namespace {

QVariantMap network(const char* ssid, bool active, bool known, int strength) {
	return {{QStringLiteral("ssid"), QString::fromLatin1(ssid)},
		{QStringLiteral("active"), active}, {QStringLiteral("known"), known},
		{QStringLiteral("strength"), strength}};
}

QStringList ssids(const QList<QVariantMap>& networks) {
	QStringList result;
	for (const QVariantMap& each : networks) {
		result.append(each.value(QStringLiteral("ssid")).toString());
	}
	return result;
}

} // namespace

class NetworkOrderTest : public QObject {
	Q_OBJECT

private slots:
	void activeThenKnownThenOthers();
	void strengthDoesNotChangeOrder();
};

void NetworkOrderTest::activeThenKnownThenOthers() {
	QList<QVariantMap> networks{network("zeta", false, false, 90),
		network("Home", false, true, 10), network("cafe", true, true, 50),
		network("alpha", false, false, 20), network("Office", false, true, 70)};
	sortNetworks(networks);
	QCOMPARE(ssids(networks),
		(QStringList{"cafe", "Home", "Office", "alpha", "zeta"}));
}

void NetworkOrderTest::strengthDoesNotChangeOrder() {
	QList<QVariantMap> first{network("b", false, false, 10), network("a", false, false, 90)};
	QList<QVariantMap> second{network("a", false, false, 5), network("b", false, false, 95)};
	sortNetworks(first);
	sortNetworks(second);
	QCOMPARE(ssids(first), ssids(second));
}

QTEST_MAIN(NetworkOrderTest)
#include "NetworkOrderTest.moc"
