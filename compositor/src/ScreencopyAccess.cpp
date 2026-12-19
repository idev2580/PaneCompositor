#include "pane/ScreencopyAccess.hpp"

#include "pane/Wlroots.hpp"

#include <cerrno>
#include <cstring>
#include <unistd.h>

namespace pane {

ScreencopyAccess::ScreencopyAccess(
	wl_display* display, wlr_screencopy_manager_v1* manager)
	: display_{display}, screencopyGlobal_{manager->global} {
	clientDestroy_.notify = &ScreencopyAccess::handleClientDestroy;
	wl_list_init(&clientDestroy_.link);
	wl_display_set_global_filter(
		display_, &ScreencopyAccess::filterGlobal, this);
}

// Runs after wl_display_destroy (Server member order), so it must not
// touch the display; by then every client is gone and the listener link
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

bool ScreencopyAccess::filterGlobal(
	const wl_client* client, const wl_global* global, void* data) {
	const auto& self = *static_cast<const ScreencopyAccess*>(data);
	if (global != self.screencopyGlobal_) {
		return true;
	}
	return client != nullptr && client == self.trustedClient_;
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
