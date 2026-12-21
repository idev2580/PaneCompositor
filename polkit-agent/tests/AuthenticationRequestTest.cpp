// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/polkit/AuthenticationRequest.hpp"
#include <QSignalSpy>
#include <QtTest>
using pane::polkit::AuthenticationRequest;
class AuthenticationRequestTest : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void submitNeedsPrompt();
    void submitHandsOverResponseOnce();
    void cancelOnlyWhileActive();
    void identitySelection();
    void beginClearsPreviousState();
};
void AuthenticationRequestTest::submitNeedsPrompt() {
    AuthenticationRequest request;
    QSignalSpy submitted{&request, &AuthenticationRequest::responseSubmitted};
    request.begin(QStringLiteral("m"), QStringLiteral("a"), {QStringLiteral("root")}, 0);
    request.submit(QStringLiteral("secret"));
    QCOMPARE(submitted.count(), 0);
}
void AuthenticationRequestTest::submitHandsOverResponseOnce() {
    AuthenticationRequest request;
    QSignalSpy submitted{&request, &AuthenticationRequest::responseSubmitted};
    request.begin(QStringLiteral("m"), QStringLiteral("a"), {QStringLiteral("root")}, 0);
    request.setError(QStringLiteral("Authentication failed"));
    request.setPrompt(QStringLiteral("Password: "), false);
    QVERIFY(request.waitingForResponse());
    request.submit(QStringLiteral("secret"));
    QCOMPARE(submitted.count(), 1);
    QCOMPARE(submitted.first().first().toString(), QStringLiteral("secret"));
    QVERIFY(!request.waitingForResponse());
    QVERIFY(request.errorText().isEmpty());
    request.submit(QStringLiteral("again"));
    QCOMPARE(submitted.count(), 1);
}
void AuthenticationRequestTest::cancelOnlyWhileActive() {
    AuthenticationRequest request;
    QSignalSpy cancelled{&request, &AuthenticationRequest::cancelRequested};
    request.cancel();
    QCOMPARE(cancelled.count(), 0);
    request.begin(QStringLiteral("m"), QStringLiteral("a"), {QStringLiteral("root")}, 0);
    request.cancel();
    QCOMPARE(cancelled.count(), 1);
    request.finish();
    QVERIFY(!request.active());
    request.cancel();
    QCOMPARE(cancelled.count(), 1);
}
void AuthenticationRequestTest::identitySelection() {
    AuthenticationRequest request;
    QSignalSpy selected{&request, &AuthenticationRequest::identitySelected};
    request.begin(QStringLiteral("m"), QStringLiteral("a"),
        {QStringLiteral("root"), QStringLiteral("admin")}, 0);
    request.selectIdentity(0);
    request.selectIdentity(5);
    QCOMPARE(selected.count(), 0);
    request.selectIdentity(1);
    QCOMPARE(selected.count(), 1);
    QCOMPARE(request.selectedIdentity(), 1);
}
void AuthenticationRequestTest::beginClearsPreviousState() {
    AuthenticationRequest request;
    request.begin(QStringLiteral("m"), QStringLiteral("a"), {QStringLiteral("root")}, 0);
    request.setPrompt(QStringLiteral("Password: "), true);
    request.setError(QStringLiteral("e"));
    request.setInfo(QStringLiteral("i"));
    request.finish();
    request.begin(QStringLiteral("m2"), QStringLiteral("a2"), {QStringLiteral("root")}, 0);
    QVERIFY(request.active());
    QVERIFY(request.prompt().isEmpty());
    QVERIFY(!request.echo());
    QVERIFY(request.errorText().isEmpty());
    QVERIFY(request.infoText().isEmpty());
    QVERIFY(!request.waitingForResponse());
}
QTEST_MAIN(AuthenticationRequestTest)
#include "AuthenticationRequestTest.moc"
