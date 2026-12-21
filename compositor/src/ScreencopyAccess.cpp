// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/ScreencopyAccess.hpp"

#include "pane/Wlroots.hpp"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <string>
#include <unistd.h>

namespace pane {

ScreencopyAccess::ScreencopyAccess(wl_display* display,
	wlr_screencopy_manager_v1* manager,
	wlr_ext_image_copy_capture_manager_v1* copyCaptureManager,
	wlr_ext_output_image_capture_source_manager_v1* outputSourceManager)
	: display_{display} {
	if (manager && manager->global) {
		captureGlobals_.push_back(manager->global);
	}
	if (copyCaptureManager && copyCaptureManager->global) {
		captureGlobals_.push_back(copyCaptureManager->global);
	}
	if (outputSourceManager && outputSourceManager->global) {
		captureGlobals_.push_back(outputSourceManager->global);
	}
	clientDestroy_.notify = &ScreencopyAccess::handleClientDestroy;
	wl_list_init(&clientDestroy_.link);
}

// Runs after wl_display_destroy (Server member order); by then every
// client is gone and the listener link
// was re-initialized by handleClientDestroy.
ScreencopyAccess::~ScreencopyAccess() {
	wl_list_remove(&clientDestroy_.link);
}

wl_client* ScreencopyAccess::admit(int serverFd) {
	if (trustedClient_) {
		wlr_log(WLR_ERROR, "A screencopy client is already connected");
		::close(serverFd);
		return nullptr;
	}
	wl_client* client = wl_client_create(display_, serverFd);
	if (!client) {
		// On failure the fd stays with the caller (wl_client_create docs).
		wlr_log(WLR_ERROR, "Failed to create the screencopy client: %s",
			std::strerror(errno));
		::close(serverFd);
		return nullptr;
	}
	trustedClient_ = client;
	wl_client_add_destroy_listener(client, &clientDestroy_);
	return client;
}

void ScreencopyAccess::revoke() {
	if (trustedClient_) {
		// The destroy listener clears trustedClient_.
		wl_client_destroy(trustedClient_);
	}
}

bool ScreencopyAccess::isTrustedPortalClient(
	const wl_client* client) noexcept {
	if (!client) {
		return false;
	}
	pid_t pid = -1;
	uid_t uid = static_cast<uid_t>(-1);
	gid_t gid = static_cast<gid_t>(-1);
	wl_client_get_credentials(
		const_cast<wl_client*>(client), &pid, &uid, &gid);
	if (pid <= 0 || uid != ::getuid()) {
		return false;
	}
	char exePath[4096]{};
	const std::string linkPath =
		"/proc/" + std::to_string(static_cast<long>(pid)) + "/exe";
	const ssize_t length =
		::readlink(linkPath.c_str(), exePath, sizeof(exePath) - 1);
	if (length <= 0) {
		return false;
	}
	exePath[length] = '\0';
	std::error_code ec;
	const std::filesystem::path binary{exePath};
	return binary.filename() == "xdg-desktop-portal-wlr";
}

bool ScreencopyAccess::allowsGlobal(
	const wl_client* client, const wl_global* global) const noexcept {
	const bool guarded = std::find(captureGlobals_.begin(),
							 captureGlobals_.end(), global) !=
		captureGlobals_.end();
	if (!guarded) {
		return true;
	}
	if (client != nullptr && client == trustedClient_) {
		return true;
	}
	return isTrustedPortalClient(client);
}

void ScreencopyAccess::handleClientDestroy(wl_listener* listener, void* data) {
	static_cast<void>(data);
	ScreencopyAccess* self = wl_container_of(listener, self, clientDestroy_);
	// The destroy signal does not need the link removed, but re-arm it
	// so a later admit() can add it again and the destructor can remove it.
	wl_list_remove(&self->clientDestroy_.link);
	wl_list_init(&self->clientDestroy_.link);
	self->trustedClient_ = nullptr;
}

} // namespace pane
