// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/polkit/IdentityLabel.hpp"
#include <QtTest>
#include <pwd.h>
#include <unistd.h>
using pane::polkit::identityLabel;
class IdentityLabelTest : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void groupsAreShownAsIs();
    void userByNameAndUid();
    void unknownUserShowsValue();
};
void IdentityLabelTest::groupsAreShownAsIs() {
    QCOMPARE(identityLabel(QStringLiteral("unix-group:wheel")), QStringLiteral("unix-group:wheel"));
}
void IdentityLabelTest::userByNameAndUid() {
    const passwd* self = ::getpwuid(::getuid());
    QVERIFY(self);
    const QString login = QString::fromLocal8Bit(self->pw_name);
    const QString byName = identityLabel(QStringLiteral("unix-user:") + login);
    const QString byUid = identityLabel(QStringLiteral("unix-user:%1").arg(::getuid()));
    QCOMPARE(byName, byUid);
    QVERIFY(byName == login || byName.endsWith(QStringLiteral("(%1)").arg(login)));
}
void IdentityLabelTest::unknownUserShowsValue() {
    QCOMPARE(identityLabel(QStringLiteral("unix-user:no-such-user-pane")), QStringLiteral("no-such-user-pane"));
}
QTEST_MAIN(IdentityLabelTest)
#include "IdentityLabelTest.moc"
