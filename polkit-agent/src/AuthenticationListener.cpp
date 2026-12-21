// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/polkit/AuthenticationListener.hpp"
#include "pane/polkit/AuthenticationRequest.hpp"
#include "pane/polkit/IdentityLabel.hpp"
#include <QDebug>
#include <QStringList>
#include <unistd.h>
namespace pane::polkit {
AuthenticationListener::AuthenticationListener(AuthenticationRequest& request, QObject* parent)
    : PolkitQt1::Agent::Listener{parent}, request_{request} {
    connect(&request_, &AuthenticationRequest::responseSubmitted, this,
        &AuthenticationListener::onResponse);
    connect(&request_, &AuthenticationRequest::cancelRequested, this, [this] {
        qInfo() << "Authentication cancelled by the user";
        finish();
    });
    connect(&request_, &AuthenticationRequest::identitySelected, this,
        &AuthenticationListener::onIdentitySelected);
}
void AuthenticationListener::initiateAuthentication(const QString& actionId,
    const QString& message, const QString& iconName, const PolkitQt1::Details& details,
    const QString& cookie, const PolkitQt1::Identity::List& identities,
    PolkitQt1::Agent::AsyncResult* result) {
    Q_UNUSED(iconName)
    Q_UNUSED(details)
    if (inProgress_ || identities.isEmpty()) {
        const QString reason = inProgress_
            ? tr("Another authentication is in progress.")
            : tr("No user to authenticate as.");
        qWarning() << "Refusing authentication for" << actionId << ":" << reason;
        result->setError(reason);
        result->setCompleted();
        delete result;
        return;
    }
    qInfo() << "Authentication requested for" << actionId;
    inProgress_ = true;
    identities_ = identities;
    cookie_ = cookie;
    result_ = result;
    failures_ = 0;
    // Prefer the logged-in user when polkit offers it (auth_self, or an
    // administrator logged in); otherwise the first administrator.
    const QString self = identityLabel(QStringLiteral("unix-user:%1").arg(::getuid()));
    QStringList labels;
    selectedIdentity_ = 0;
    for (int i = 0; i < identities_.size(); ++i) {
        labels.append(identityLabel(identities_.at(i)));
        if (labels.last() == self) selectedIdentity_ = i;
    }
    request_.begin(message, actionId, labels, selectedIdentity_);
    startSession();
}
bool AuthenticationListener::initiateAuthenticationFinish() {
    return true;
}
void AuthenticationListener::cancelAuthentication() {
    qInfo() << "Authentication cancelled by polkit";
    finish();
}
void AuthenticationListener::startSession() {
    auto* session = new PolkitQt1::Agent::Session{identities_.at(selectedIdentity_), cookie_, result_, this};
    session_ = session;
    connect(session, &PolkitQt1::Agent::Session::request, this,
        &AuthenticationListener::onSessionRequest);
    connect(session, &PolkitQt1::Agent::Session::completed, this,
        &AuthenticationListener::onSessionCompleted);
    connect(session, &PolkitQt1::Agent::Session::showError, &request_,
        &AuthenticationRequest::setError);
    connect(session, &PolkitQt1::Agent::Session::showInfo, &request_,
        &AuthenticationRequest::setInfo);
    sessionRunning_ = true;
    session->initiate();
}
void AuthenticationListener::dropSession() {
    if (!session_) return;
    PolkitQt1::Agent::Session* session = session_;
    session_.clear();
    disconnect(session, nullptr, this, nullptr);
    disconnect(session, nullptr, &request_, nullptr);
    if (sessionRunning_) session->cancel();
    sessionRunning_ = false;
    session->deleteLater();
}
void AuthenticationListener::finish() {
    if (!inProgress_) return;
    inProgress_ = false;
    dropSession();
    if (result_) {
        result_->setCompleted();
        delete result_;
        result_ = nullptr;
    }
    identities_.clear();
    cookie_.clear();
    request_.finish();
}
void AuthenticationListener::onSessionRequest(const QString& prompt, bool echo) {
    request_.setPrompt(prompt, echo);
}
void AuthenticationListener::onSessionCompleted(bool gainedAuthorization) {
    sessionRunning_ = false;
    if (gainedAuthorization) {
        qInfo() << "Authentication succeeded";
        finish();
        return;
    }
    ++failures_;
    qInfo() << "Authentication failed, try" << failures_ << "of" << maximumTries;
    if (failures_ >= maximumTries) {
        finish();
        return;
    }
    dropSession();
    request_.setError(tr("Authentication failed. Try again."));
    startSession();
}
void AuthenticationListener::onResponse(const QString& response) {
    if (session_ && sessionRunning_) session_->setResponse(response);
}
void AuthenticationListener::onIdentitySelected(int index) {
    if (!inProgress_ || index < 0 || index >= identities_.size()) return;
    selectedIdentity_ = index;
    failures_ = 0;
    dropSession();
    startSession();
}
}
