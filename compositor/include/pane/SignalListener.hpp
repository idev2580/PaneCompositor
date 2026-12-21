// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <type_traits>
#include <wayland-server-core.h>

namespace pane {

class SignalListener final {
public:
	SignalListener(void* owner, wl_notify_func_t notify) noexcept
		: owner_{owner} {
		listener_.notify = notify;
		wl_list_init(&listener_.link);
	}

	~SignalListener() { disconnect(); }

	SignalListener(const SignalListener&) = delete;
	SignalListener& operator=(const SignalListener&) = delete;
	SignalListener(SignalListener&&) = delete;
	SignalListener& operator=(SignalListener&&) = delete;

	void connect(wl_signal& signal) noexcept {
		disconnect();
		wl_signal_add(&signal, &listener_);
	}

	void connectFirst(wl_signal& signal) noexcept {
		disconnect();
		wl_list_insert(&signal.listener_list, &listener_.link);
	}

	void disconnect() noexcept {
		if (listener_.link.next != &listener_.link) {
			wl_list_remove(&listener_.link);
			wl_list_init(&listener_.link);
		}
	}

	template <typename Owner>
	static Owner& owner(wl_listener* listener) noexcept {
		auto* self = reinterpret_cast<SignalListener*>(listener);
		return *static_cast<Owner*>(self->owner_);
	}

private:
	// This must remain the first member: Wayland passes its address to callbacks.
	wl_listener listener_{};
	void* owner_{};
};

static_assert(std::is_standard_layout_v<SignalListener>);

} // namespace pane
