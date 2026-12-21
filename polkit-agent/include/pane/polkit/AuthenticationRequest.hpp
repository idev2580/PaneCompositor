// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QObject>
#include <QString>
#include <QStringList>
namespace pane::polkit {
// State of the authentication currently shown to the user, and the
// user's answers. AuthenticationListener drives it; the QML dialog binds
// to it. The typed response is handed over through responseSubmitted and
// never stored here.
class AuthenticationRequest final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(QString actionId READ actionId NOTIFY changed)
    Q_PROPERTY(QStringList identities READ identities NOTIFY changed)
    Q_PROPERTY(int selectedIdentity READ selectedIdentity NOTIFY changed)
    Q_PROPERTY(QString prompt READ prompt NOTIFY changed)
    Q_PROPERTY(bool echo READ echo NOTIFY changed)
    Q_PROPERTY(bool waitingForResponse READ waitingForResponse NOTIFY changed)
    Q_PROPERTY(QString errorText READ errorText NOTIFY changed)
    Q_PROPERTY(QString infoText READ infoText NOTIFY changed)
public:
    explicit AuthenticationRequest(QObject* parent = nullptr);
    bool active() const { return active_; }
    QString message() const { return message_; }
    QString actionId() const { return actionId_; }
    QStringList identities() const { return identities_; }
    int selectedIdentity() const { return selectedIdentity_; }
    QString prompt() const { return prompt_; }
    bool echo() const { return echo_; }
    bool waitingForResponse() const { return waitingForResponse_; }
    QString errorText() const { return errorText_; }
    QString infoText() const { return infoText_; }

    // Called by the listener.
    void begin(const QString& message, const QString& actionId,
        const QStringList& identities, int selectedIdentity);
    void setPrompt(const QString& prompt, bool echo);
    void setError(const QString& text);
    void setInfo(const QString& text);
    void finish();

    // Called by the dialog.
    Q_INVOKABLE void submit(const QString& response);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void selectIdentity(int index);
Q_SIGNALS:
    void changed();
    void responseSubmitted(const QString& response);
    void cancelRequested();
    void identitySelected(int index);
private:
    bool active_{false};
    QString message_;
    QString actionId_;
    QStringList identities_;
    int selectedIdentity_{0};
    QString prompt_;
    bool echo_{false};
    bool waitingForResponse_{false};
    QString errorText_;
    QString infoText_;
};
}
