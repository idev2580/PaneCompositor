// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/lockscreen/PamCheck.hpp"

#include <QFileInfo>

#include <security/pam_appl.h>

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <pwd.h>
#include <vector>
#include <unistd.h>

namespace pane::lockscreen {
namespace {

// PAM looks for service files in these directories (pam.d(5)); a
// service without a file falls back to "other", which denies.
bool serviceInstalled(const char* name) {
	for (const char* directory : {"/etc/pam.d/", "/usr/lib/pam.d/",
			 "/usr/etc/pam.d/"}) {
		if (QFileInfo::exists(QString::fromLatin1(directory) +
				QString::fromLatin1(name))) {
			return true;
		}
	}
	return false;
}

// The PAM conversation (pam_conv(3)): answers every hidden prompt with
// the password and ignores informational messages.
int converse(int count, const pam_message** messages,
	pam_response** responses, void* data) {
	if (count <= 0 || !responses) {
		return PAM_CONV_ERR;
	}
	const auto* password = static_cast<const QByteArray*>(data);
	auto* replies = static_cast<pam_response*>(
		std::calloc(static_cast<std::size_t>(count), sizeof(pam_response)));
	if (!replies) {
		return PAM_BUF_ERR;
	}
	for (int index = 0; index < count; ++index) {
		switch (messages[index]->msg_style) {
		case PAM_PROMPT_ECHO_OFF:
		case PAM_PROMPT_ECHO_ON:
			// PAM frees each response with free(3).
			replies[index].resp = ::strdup(password->constData());
			if (!replies[index].resp) {
				for (int done = 0; done < index; ++done) {
					std::free(replies[done].resp);
				}
				std::free(replies);
				return PAM_BUF_ERR;
			}
			break;
		case PAM_ERROR_MSG:
		case PAM_TEXT_INFO:
		default:
			break;
		}
	}
	*responses = replies;
	return PAM_SUCCESS;
}

} // namespace

QByteArray pamServiceName() {
	for (const char* name : {"pane-lockscreen", "kde"}) {
		if (serviceInstalled(name)) {
			return QByteArray{name};
		}
	}
	return QByteArrayLiteral("login");
}

QByteArray currentUserName(bool allowEnvironment) {
	long suggested = ::sysconf(_SC_GETPW_R_SIZE_MAX);
	std::vector<char> buffer(suggested > 0 ? static_cast<std::size_t>(suggested)
										   : 16384U);
	for (;;) {
		passwd entry{};
		passwd* user = nullptr;
		const int result = ::getpwuid_r(::getuid(), &entry, buffer.data(),
			buffer.size(), &user);
		if (result == ERANGE && buffer.size() < (1U << 20U)) {
			buffer.resize(buffer.size() * 2);
			continue;
		}
		if (result == 0 && user && user->pw_name) {
			return QByteArray{user->pw_name};
		}
		return allowEnvironment ? qgetenv("USER") : QByteArray{};
	}
}

bool checkPassword(const QByteArray& password, bool refreshCredentials) {
	// The account to check never comes from the environment.
	const QByteArray userName = currentUserName(false);
	if (userName.isEmpty()) {
		return false;
	}
	const QByteArray service = pamServiceName();
	pam_conv conversation{&converse, const_cast<QByteArray*>(&password)};
	pam_handle_t* handle = nullptr;
	int result = pam_start(service.constData(), userName.constData(),
		&conversation, &handle);
	if (result != PAM_SUCCESS) {
		return false;
	}
	result = pam_authenticate(handle, 0);
	if (result == PAM_SUCCESS && refreshCredentials) {
		// Like other lock screens: renew credentials such as Kerberos
		// tickets. A failure here does not keep the user locked out.
		static_cast<void>(pam_setcred(handle, PAM_REFRESH_CRED));
	}
	pam_end(handle, result);
	return result == PAM_SUCCESS;
}

} // namespace pane::lockscreen
