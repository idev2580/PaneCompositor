#include "pane/shell/NotificationServer.hpp"
#include <QSignalSpy>
#include <QtTest>
using pane::shell::NotificationServer;
namespace {
uint notify(NotificationServer& server, uint replaces, int timeout, const QVariantMap& hints = {}) {
    return server.Notify(QStringLiteral("app"), replaces, {}, QStringLiteral("summary"), {}, {}, hints, timeout);
}
QVariantMap transientHint() { return {{QStringLiteral("transient"), true}}; }
QVariantMap criticalHint() { return {{QStringLiteral("urgency"), QVariant::fromValue(uchar{2})}}; }
}
class NotificationServerTest : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void idsAreNonZeroAndCounted() {
        NotificationServer server;
        QSignalSpy count{&server, &NotificationServer::countChanged};
        const uint a = notify(server, 0, 0);
        const uint b = notify(server, 0, 0);
        QVERIFY(a != 0);
        QVERIFY(b != 0);
        QVERIFY(a != b);
        QCOMPARE(server.count(), 2);
        QCOMPARE(count.size(), 2);
    }
    void replaceKeepsIdAndCount() {
        NotificationServer server;
        const uint a = notify(server, 0, 0);
        QCOMPARE(notify(server, a, 0), a);
        QCOMPARE(server.count(), 1);
        // An unknown replaces_id is returned and held as a new notification.
        QCOMPARE(notify(server, 4000, 0), 4000u);
        QCOMPARE(server.count(), 2);
        // New IDs skip held ones: a+1 is taken through replaces_id first.
        QCOMPARE(notify(server, a + 1, 0), a + 1);
        QCOMPARE(notify(server, 0, 0), a + 2);
    }
    void closeRemovesAndSignals() {
        NotificationServer server;
        QSignalSpy closed{&server, &NotificationServer::NotificationClosed};
        const uint a = notify(server, 0, 0);
        server.CloseNotification(a);
        QCOMPARE(server.count(), 0);
        QCOMPARE(closed.size(), 1);
        QCOMPARE(closed.at(0).at(0).toUInt(), a);
        QCOMPARE(closed.at(0).at(1).toUInt(), uint{NotificationServer::Closed});
        // Unknown IDs still get the signal, as in Plasma.
        server.CloseNotification(a);
        QCOMPARE(closed.size(), 2);
        QCOMPARE(server.count(), 0);
    }
    void expiredStaysCounted() {
        NotificationServer server;
        QSignalSpy closed{&server, &NotificationServer::NotificationClosed};
        const uint a = notify(server, 0, 30);
        QVERIFY(closed.wait(1000));
        QCOMPARE(closed.at(0).at(0).toUInt(), a);
        QCOMPARE(closed.at(0).at(1).toUInt(), uint{NotificationServer::Expired});
        QCOMPARE(server.count(), 1);
        // The sender can still take it away.
        server.CloseNotification(a);
        QCOMPARE(server.count(), 0);
    }
    void transientIsRemovedOnExpiry() {
        NotificationServer server;
        QSignalSpy closed{&server, &NotificationServer::NotificationClosed};
        notify(server, 0, 30, transientHint());
        QCOMPARE(server.count(), 1);
        QVERIFY(closed.wait(1000));
        QCOMPARE(closed.at(0).at(1).toUInt(), uint{NotificationServer::Expired});
        QCOMPARE(server.count(), 0);
    }
    void criticalAndZeroNeverExpire() {
        NotificationServer server;
        QSignalSpy closed{&server, &NotificationServer::NotificationClosed};
        notify(server, 0, 30, criticalHint());
        notify(server, 0, 0, transientHint());
        QVERIFY(!closed.wait(200));
        QCOMPARE(server.count(), 2);
    }
    void closedTimerDoesNotExpireReplacement() {
        NotificationServer server;
        QSignalSpy closed{&server, &NotificationServer::NotificationClosed};
        const uint a = notify(server, 0, 30, transientHint());
        server.CloseNotification(a);
        // Same ID again, never expiring: the old timer must not touch it.
        notify(server, a, 0, transientHint());
        QVERIFY(!closed.wait(200));
        QCOMPARE(closed.size(), 1);
        QCOMPARE(server.count(), 1);
    }
    void transientReplacementOfExpiredExpires() {
        NotificationServer server;
        QSignalSpy closed{&server, &NotificationServer::NotificationClosed};
        const uint a = notify(server, 0, 30);
        QVERIFY(closed.wait(1000));
        QCOMPARE(server.count(), 1);
        notify(server, a, 30, transientHint());
        QVERIFY(closed.wait(1000));
        QCOMPARE(server.count(), 0);
    }
    void replacementOfExpiredExpiresAgain() {
        NotificationServer server;
        QSignalSpy closed{&server, &NotificationServer::NotificationClosed};
        const uint a = notify(server, 0, 30);
        QVERIFY(closed.wait(1000));
        notify(server, a, 30);
        QVERIFY(closed.wait(1000));
        QCOMPARE(closed.size(), 2);
        QCOMPARE(server.count(), 1);
    }
    void limitDiscardsOldestHalf() {
        NotificationServer server;
        QSignalSpy closed{&server, &NotificationServer::NotificationClosed};
        const uint first = notify(server, 0, 0);
        for (qsizetype i = 1; i < NotificationServer::maxNotifications; ++i) notify(server, 0, 0);
        QCOMPARE(server.count(), NotificationServer::maxNotifications);
        notify(server, 0, 0);
        QCOMPARE(server.count(), NotificationServer::maxNotifications / 2 + 1);
        QCOMPARE(closed.size(), NotificationServer::maxNotifications / 2);
        QCOMPARE(closed.at(0).at(0).toUInt(), first);
        QCOMPARE(closed.at(0).at(1).toUInt(), uint{NotificationServer::Expired});
    }
    void serverInformation() {
        NotificationServer server;
        QString vendor, version, spec;
        QCOMPARE(server.GetServerInformation(vendor, version, spec), QStringLiteral("Pane Shell"));
        QCOMPARE(spec, QStringLiteral("1.2"));
        QVERIFY(!version.isEmpty());
        QCOMPARE(server.GetCapabilities(), QStringList{QStringLiteral("persistence")});
    }
};
QTEST_GUILESS_MAIN(NotificationServerTest)
#include "NotificationServerTest.moc"
