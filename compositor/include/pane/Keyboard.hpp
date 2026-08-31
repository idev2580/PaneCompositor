#pragma once

#include "pane/SignalListener.hpp"

#include <array>
#include <cstdint>
#include <linux/input-event-codes.h>
#include <memory>

struct wlr_input_device;
struct wlr_keyboard;

namespace pane {

class Server;

class Keyboard final {
public:
	static std::unique_ptr<Keyboard> create(Server& server,
		wlr_input_device* device);
	~Keyboard() = default;

	Keyboard(const Keyboard&) = delete;
	Keyboard& operator=(const Keyboard&) = delete;

private:
	Keyboard(Server& server, wlr_input_device* device) noexcept;
	bool initialize();
	bool handleShortcut(std::uint32_t keysym);

	static void handleModifiers(wl_listener* listener, void* data);
	static void handleKey(wl_listener* listener, void* data);
	static void handleDestroy(wl_listener* listener, void* data);

	Server& server_;
	wlr_input_device* device_{};
	wlr_keyboard* keyboard_{};
	std::array<bool, KEY_MAX + 1> suppressedKeys_{};
	SignalListener modifiersListener_;
	SignalListener keyListener_;
	SignalListener destroyListener_;
};

} // namespace pane
