// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <PolkitQt1/Agent/Listener>
#include <PolkitQt1/Agent/Session>
#include <PolkitQt1/Identity>
#include <QPointer>
#include <QString>
namespace pane::polkit {
class AuthenticationRequest;
// polkit authentication agent for this login session. polkitd calls
// initiateAuthentication when a process of the session asks for an
// action whose policy is auth_admin/auth_self (for example adding a
// NetworkManager connection for all users). The listener runs one
// PolkitQt1::Agent::Session for the chosen identity, passes its PAM
// prompts to the dialog through AuthenticationRequest, and allows three
// tries, like polkit-kde-agent-1. Only one authentication runs at a time;
// a second request is refused.
class AuthenticationListener final : public PolkitQt1::Agent::Listener {
    Q_OBJECT
public:
    explicit AuthenticationListener(AuthenticationRequest& request, QObject* parent = nullptr);
    static constexpr int maximumTries = 3;
public Q_SLOTS:
    void initiateAuthentication(const QString& actionId, const QString& message,
        const QString& iconName, const PolkitQt1::Details& details, const QString& cookie,
        const PolkitQt1::Identity::List& identities,
        PolkitQt1::Agent::AsyncResult* result) override;
    bool initiateAuthenticationFinish() override;
    void cancelAuthentication() override;
private:
    void startSession();
    // Stops listening to the current session, cancels it if PAM is still
    // running, and schedules its deletion.
    void dropSession();
    void finish();
    void onSessionRequest(const QString& prompt, bool echo);
    void onSessionCompleted(bool gainedAuthorization);
    void onResponse(const QString& response);
    void onIdentitySelected(int index);

    AuthenticationRequest& request_;
    PolkitQt1::Identity::List identities_;
    QString cookie_;
    PolkitQt1::Agent::AsyncResult* result_{nullptr};
    QPointer<PolkitQt1::Agent::Session> session_;
    // polkit-qt-1 frees the underlying PolkitAgentSession when it
    // completes; cancel() must not be called after that.
    bool sessionRunning_{false};
    bool inProgress_{false};
    int selectedIdentity_{0};
    int failures_{0};
};
}
