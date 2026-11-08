#pragma once

#include "pane/SignalListener.hpp"

#include <cstdint>
#include <map>
#include <memory>

struct wlr_input_device;

namespace pane {

class Server;

class Touch final {
public:
	static std::unique_ptr<Touch> create(Server& server, wlr_input_device* device);
	~Touch();
	Touch(const Touch&) = delete;
	Touch& operator=(const Touch&) = delete;

private:
	Touch(Server& server, wlr_input_device* device) noexcept;
	void cancelPoints();
	static void handleDown(wl_listener* listener, void* data);
	static void handleMotion(wl_listener* listener, void* data);
	static void handleUp(wl_listener* listener, void* data);
	static void handleCancel(wl_listener* listener, void* data);
	static void handleFrame(wl_listener* listener, void* data);
	static void handleDestroy(wl_listener* listener, void* data);

	Server& server_;
	wlr_input_device* device_;
	// Device-local IDs are translated to IDs unique across the seat.
	std::map<std::int32_t, std::int32_t> points_;
	SignalListener downListener_;
	SignalListener motionListener_;
	SignalListener upListener_;
	SignalListener cancelListener_;
	SignalListener frameListener_;
	SignalListener destroyListener_;
};

} // namespace pane
