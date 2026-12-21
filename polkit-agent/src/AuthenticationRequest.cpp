// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/polkit/AuthenticationRequest.hpp"
namespace pane::polkit {
AuthenticationRequest::AuthenticationRequest(QObject* parent) : QObject{parent} {}
void AuthenticationRequest::begin(const QString& message, const QString& actionId,
    const QStringList& identities, int selectedIdentity) {
    active_ = true;
    message_ = message;
    actionId_ = actionId;
    identities_ = identities;
    selectedIdentity_ = selectedIdentity;
    prompt_.clear();
    echo_ = false;
    waitingForResponse_ = false;
    errorText_.clear();
    infoText_.clear();
    Q_EMIT changed();
}
void AuthenticationRequest::setPrompt(const QString& prompt, bool echo) {
    prompt_ = prompt;
    echo_ = echo;
    waitingForResponse_ = true;
    Q_EMIT changed();
}
void AuthenticationRequest::setError(const QString& text) {
    errorText_ = text;
    Q_EMIT changed();
}
void AuthenticationRequest::setInfo(const QString& text) {
    infoText_ = text;
    Q_EMIT changed();
}
void AuthenticationRequest::finish() {
    if (!active_) return;
    active_ = false;
    waitingForResponse_ = false;
    Q_EMIT changed();
}
void AuthenticationRequest::submit(const QString& response) {
    if (!active_ || !waitingForResponse_) return;
    // Input is disabled until the next prompt from the session.
    waitingForResponse_ = false;
    errorText_.clear();
    Q_EMIT changed();
    Q_EMIT responseSubmitted(response);
}
void AuthenticationRequest::cancel() {
    if (!active_) return;
    Q_EMIT cancelRequested();
}
void AuthenticationRequest::selectIdentity(int index) {
    if (!active_ || index < 0 || index >= identities_.size() || index == selectedIdentity_) return;
    selectedIdentity_ = index;
    waitingForResponse_ = false;
    errorText_.clear();
    Q_EMIT changed();
    Q_EMIT identitySelected(index);
}
}
