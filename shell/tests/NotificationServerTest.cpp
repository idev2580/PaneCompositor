// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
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
    void listIsNewestFirstWithText() {
        NotificationServer server;
        const uint a = server.Notify(QStringLiteral("Mail"), 0, {}, QStringLiteral("one"), QStringLiteral("body1"), {}, {}, 0);
        const uint b = server.Notify(QStringLiteral("Chat"), 0, {}, QStringLiteral("two"), {}, {}, {}, 0);
        auto* model = qobject_cast<pane::shell::KeyedListModel*>(server.list());
        QVERIFY(model);
        QCOMPARE(model->rows().size(), 2);
        QCOMPARE(model->rows().at(0).value(QStringLiteral("id")).toUInt(), b);
        QCOMPARE(model->rows().at(1).value(QStringLiteral("id")).toUInt(), a);
        QCOMPARE(model->rows().at(1).value(QStringLiteral("appName")).toString(), QStringLiteral("Mail"));
        QCOMPARE(model->rows().at(1).value(QStringLiteral("summary")).toString(), QStringLiteral("one"));
        QCOMPARE(model->rows().at(1).value(QStringLiteral("body")).toString(), QStringLiteral("body1"));
        // Replacing updates the text in place.
        server.Notify(QStringLiteral("Mail"), a, {}, QStringLiteral("one more"), {}, {}, {}, 0);
        QCOMPARE(model->rows().size(), 2);
        QCOMPARE(model->rows().at(1).value(QStringLiteral("summary")).toString(), QStringLiteral("one more"));
    }
    void listFollowsCloseAndExpiry() {
        NotificationServer server;
        auto* model = qobject_cast<pane::shell::KeyedListModel*>(server.list());
        QSignalSpy closed{&server, &NotificationServer::NotificationClosed};
        const uint a = notify(server, 0, 0);
        notify(server, 0, 30, transientHint());
        QCOMPARE(model->rows().size(), 2);
        QVERIFY(closed.wait(1000));
        QCOMPARE(model->rows().size(), 1);
        server.CloseNotification(a);
        QCOMPARE(model->rows().size(), 0);
    }
    void bodyMarkupIsRemoved() {
        QCOMPARE(NotificationServer::plainBody(QStringLiteral("plain\nlines")), QStringLiteral("plain\nlines"));
        QCOMPARE(NotificationServer::plainBody(QStringLiteral("<b>Hi</b> &amp; <i>bye</i><br/>x &lt;y&gt;")),
            QStringLiteral("Hi & bye\nx <y>"));
        QCOMPARE(NotificationServer::plainBody(QStringLiteral("<a href=\"https://e.x\">link</a>")), QStringLiteral("link"));
        // A "<" that starts no tag stays.
        QCOMPARE(NotificationServer::plainBody(QStringLiteral("a < b and c > d")), QStringLiteral("a < b and c > d"));
        QCOMPARE(NotificationServer::plainBody(QStringLiteral("x <3 y")), QStringLiteral("x <3 y"));
        // &amp; last: an escaped entity stays an entity.
        QCOMPARE(NotificationServer::plainBody(QStringLiteral("&amp;lt;")), QStringLiteral("&lt;"));
        QCOMPARE(NotificationServer::plainBody(QStringLiteral("it&#39;s &#x41;")), QStringLiteral("it's A"));
        QCOMPARE(NotificationServer::plainBody(QStringLiteral("line<br>\r\nnext")), QStringLiteral("line\nnext"));
        QCOMPARE(NotificationServer::plainBody(QStringLiteral("  hi\n")), QStringLiteral("hi"));
    }
    void dismissByUser() {
        NotificationServer server;
        QSignalSpy closed{&server, &NotificationServer::NotificationClosed};
        const uint a = notify(server, 0, 0);
        const uint b = notify(server, 0, 0);
        const uint c = notify(server, 0, 0);
        server.dismiss(b);
        QCOMPARE(server.count(), 2);
        QCOMPARE(closed.size(), 1);
        QCOMPARE(closed.at(0).at(0).toUInt(), b);
        QCOMPARE(closed.at(0).at(1).toUInt(), uint{NotificationServer::Dismissed});
        server.dismiss(b);
        QCOMPARE(closed.size(), 1);
        QSignalSpy count{&server, &NotificationServer::countChanged};
        server.dismissAll();
        QCOMPARE(server.count(), 0);
        QCOMPARE(count.size(), 1);
        QCOMPARE(closed.size(), 3);
        QList<uint> ids{closed.at(1).at(0).toUInt(), closed.at(2).at(0).toUInt()};
        std::sort(ids.begin(), ids.end());
        QCOMPARE(ids, (QList<uint>{a, c}));
        QCOMPARE(closed.at(2).at(1).toUInt(), uint{NotificationServer::Dismissed});
        QCOMPARE(qobject_cast<pane::shell::KeyedListModel*>(server.list())->rows().size(), 0);
    }
    void serverInformation() {
        NotificationServer server;
        QString vendor, version, spec;
        QCOMPARE(server.GetServerInformation(vendor, version, spec), QStringLiteral("Pane Shell"));
        QCOMPARE(spec, QStringLiteral("1.2"));
        QVERIFY(!version.isEmpty());
        QCOMPARE(server.GetCapabilities(), (QStringList{QStringLiteral("body"), QStringLiteral("persistence")}));
    }
};
QTEST_GUILESS_MAIN(NotificationServerTest)
#include "NotificationServerTest.moc"
