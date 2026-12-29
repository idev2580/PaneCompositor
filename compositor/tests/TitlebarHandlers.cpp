// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
// A real headless compositor, Xwayland and one XCB client. Inject local
// events through the attached wlroots device, remote ones via EisInputBridge.
#include "pane/Cursor.hpp"
#include "pane/EisInputBridge.hpp"
#include "pane/EisServer.hpp"
#include "pane/PowerManager.hpp"
#include "pane/Server.hpp"
#include "pane/Touch.hpp"
#include "pane/XwaylandManager.hpp"
#include "pane/XwaylandView.hpp"

extern "C" {
#include <wlr/interfaces/wlr_touch.h>
#include <wlr/xwayland/xwayland.h>
#include <xcb/xcb.h>
}

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <future>
#include <iostream>
#include <string>

namespace {
using namespace pane;
using Part = XwaylandTitleBar::Part;

void require(bool ok, const char* message) {
	if (ok) return;
	std::cerr << "FAIL: " << message << '\n';
	std::exit(EXIT_FAILURE);
}

struct Client {
	xcb_connection_t* connection{};
	xcb_atom_t closeAtom{};

	void expectCloses(Server& server, bool remote, const char* gesture, int expected) const {
		// X11 orders requests per connection. First wait for the XWM's
		// SendEvent to be processed, then read the client's queue through
		// a later reply. A flush or a client-only round trip is not enough.
		const auto sync = [](xcb_connection_t* c) {
			require(c, "X11 connection ready");
			auto* reply = xcb_get_input_focus_reply(c, xcb_get_input_focus(c), nullptr);
			require(reply, "X11 round trip");
			std::free(reply);
		};
		sync(wlr_xwayland_get_xwm_connection(server.xwayland()->handle()));
		sync(connection);
		int count = 0;
		while (auto* event = xcb_poll_for_event(connection)) {
			require(event->response_type != 0, "unexpected X11 error");
			if ((event->response_type & 0x7f) == XCB_CLIENT_MESSAGE &&
					reinterpret_cast<xcb_client_message_event_t*>(event)->data.data32[0] == closeAtom)
				++count;
			std::free(event);
		}
		if (count != expected) {
			std::cerr << "FAIL: " << (remote ? "remote" : "local") << ' ' << gesture
				<< ": expected " << expected << " WM_DELETE_WINDOW, got " << count << '\n';
			std::exit(EXIT_FAILURE);
		}
	}
};

// Connecting starts lazy Xwayland, so do not block the Wayland event loop.
Client connectClient() {
	auto* c = xcb_connect(nullptr, nullptr);
	require(!xcb_connection_has_error(c), "connect to nested Xwayland");
	auto* screen = xcb_setup_roots_iterator(xcb_get_setup(c)).data;
	const auto window = xcb_generate_id(c);
	xcb_create_window(c, XCB_COPY_FROM_PARENT, window, screen->root, 200, 150,
		480, 300, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT, screen->root_visual,
		XCB_CW_BACK_PIXEL, &screen->white_pixel);
	const auto atom = [c](const char* name) {
		const auto request = xcb_intern_atom(c, 0, static_cast<uint16_t>(std::strlen(name)), name);
		auto* reply = xcb_intern_atom_reply(c, request, nullptr);
		require(reply, "intern WM protocol atom");
		const auto value = reply->atom;
		std::free(reply);
		return value;
	};
	const auto close = atom("WM_DELETE_WINDOW");
	xcb_change_property(c, XCB_PROP_MODE_REPLACE, window, atom("WM_PROTOCOLS"),
		XCB_ATOM_ATOM, 32, 1, &close);
	xcb_map_window(c, window);
	xcb_flush(c);
	return {c, close};
}

void logTouch(void* data, wl_protocol_logger_type type,
		const wl_protocol_logger_message* message) {
	if (type != WL_PROTOCOL_LOGGER_EVENT ||
			std::strcmp(wl_resource_get_class(message->resource), "wl_touch") != 0) return;
	const std::string_view name = message->message->name;
	if (name != "frame") {
		auto& events = *static_cast<std::string*>(data);
		events += name;
		events += ' ';
	}
}

struct Input {
	Server& server;
	wlr_touch& device;
	bool remote;
	wlr_box layout;
	EisInputBridge& bridge;
	static constexpr int id = 7;

	void down(double x, double y) {
		if (remote) return bridge.touchDown("remote", id, x, y, 100);
		wlr_touch_down_event event{&device, 100, id,
			(x - layout.x) / layout.width, (y - layout.y) / layout.height};
		wl_signal_emit_mutable(&device.events.down, &event);
	}
	void move(double x, double y) {
		if (remote) return bridge.touchMotion("remote", id, x, y, 120);
		wlr_touch_motion_event event{&device, 120, id,
			(x - layout.x) / layout.width, (y - layout.y) / layout.height};
		wl_signal_emit_mutable(&device.events.motion, &event);
	}
	void up(std::uint32_t time = 150) {
		if (remote) return bridge.touchUp("remote", id, false, time);
		wlr_touch_up_event event{&device, time, id};
		wl_signal_emit_mutable(&device.events.up, &event);
	}
	void cancel() {
		if (remote) return bridge.touchUp("remote", id, true, 140);
		wlr_touch_cancel_event event{&device, 140, id};
		wl_signal_emit_mutable(&device.events.cancel, &event);
	}
};

void exercise(Input& input, Input& other, XwaylandView& view, std::string& events,
		const Client& client) {
	auto& cursor = input.server.cursor();
	auto& node = view.sceneTree()->node;
	const int x = node.x + 24, y = node.y + 20;
	const int clientY = y + XwaylandTitleBar::height;
	events.clear();
	input.down(x, clientY);
	input.move(x + 5, clientY + 5);
	input.up();
	require(events == "down motion up ", "client touch sequence");

	for (const auto button : {Part::Minimize, Part::Maximize, Part::Close}) {
		const int index = button == Part::Minimize ? 3 : button == Part::Maximize ? 2 : 1;
		const int bx = node.x + view.geometry().width - index * XwaylandTitleBar::buttonWidth + 2;
		Part hit;
		require(cursor.titleBarAt(bx, y, hit) == &view && hit == button, "actual title bar hit");
		const auto unchanged = [&](const char* gesture) {
			client.expectCloses(input.server, input.remote, gesture, 0);
			require(!view.minimized() && !view.maximizedState(), "unexpected window action");
		};
		input.down(bx, y);
		input.up(900);
		unchanged("800ms hold");
		input.down(bx, y);
		input.move(bx, y + 30);
		input.move(bx, y);
		input.up();
		unchanged("leave and return");
		input.down(bx, y);
		input.move(bx + 12, y);
		input.move(bx, y);
		input.up();
		unchanged("distance cancellation");
		input.down(bx, y);
		input.cancel();
		input.up();
		unchanged("cancel");
		input.down(bx, y);
		events.clear();
		other.down(x, clientY);
		other.move(x + 3, clientY);
		other.up();
		input.up();
		require(events == "down motion up ", "mixed contacts preserve client events");
		unchanged("second contact on client");
		other.down(x, clientY);
		input.down(bx, y);
		other.up();
		input.up();
		unchanged("first contact on client");
		if (input.remote) {
			input.down(bx, y);
			input.server.cancelAllTouches();
			input.up();
			unchanged("cancel all");
			input.down(bx, y);
			input.bridge.cancelTouches("remote");
			input.up();
			unchanged("session end");
			input.down(bx, y);
			input.bridge.touchDown("another", input.id, x, clientY, 110);
			input.bridge.touchUp("another", input.id, false, 130);
			input.up();
			unchanged("second remote session");
		} else {
			// Cancelling a remote ID ends both client points, but the
			// other remote finger still prevents a new local tap.
			events.clear();
			other.down(x, clientY);
			other.bridge.touchDown("remote", other.id + 1, x + 3, clientY, 110);
			other.cancel();
			require(events == "down down cancel ", "client-wide cancellation");
			input.down(bx, y);
			input.up();
			unchanged("remaining remote finger");
			other.bridge.touchUp("remote", other.id + 1, false, 140);
			require(events == "down down cancel ", "no client up after cancellation");
		}
		input.down(bx, y);
		client.expectCloses(input.server, input.remote, "before release", 0);
		input.up();
		client.expectCloses(input.server, input.remote, "short tap", button == Part::Close ? 1 : 0);
		require(view.minimized() == (button == Part::Minimize), "short minimize");
		require(view.maximizedState() == (button == Part::Maximize), "short maximize");
		input.up();
		client.expectCloses(input.server, input.remote, "duplicate release", 0);
		require(view.minimized() == (button == Part::Minimize) &&
			view.maximizedState() == (button == Part::Maximize), "duplicate release changed state");
		if (view.minimized()) view.setMinimized(false);
		if (view.maximizedState()) view.setMaximized(false);
	}
	const int before = node.x;
	input.down(x, y);
	require(cursor.grabbedView() == &view, "title bar drag starts");
	input.move(x + 32, y);
	input.up();
	client.expectCloses(input.server, input.remote, "drag", 0);
	require(!cursor.grabbedView() && node.x > before + 30, "drag moves and releases");
	std::cout << (input.remote ? "remote" : "local")
		<< ": client, buttons, mixed contacts, drag passed; WM_DELETE_WINDOW only on short tap (1)\n";
}

struct Test {
	Server& server;
	wl_event_source* timer{};
	std::future<Client> connecting;
	Client client;
	std::string events;
	int attempts{};
	bool passed{};

	static int tick(void* data) {
		auto& test = *static_cast<Test*>(data);
		require(++test.attempts < 500, "waiting for Xwayland window");
		if (test.step()) test.server.terminate();
		else wl_event_source_timer_update(test.timer, 20);
		return 0;
	}

	bool step() {
		if (!client.connection) {
			if (!connecting.valid()) connecting = std::async(std::launch::async, connectClient);
			if (connecting.wait_for(std::chrono::seconds{0}) != std::future_status::ready)
				return false;
			client = connecting.get();
		}
		const auto views = server.stackedViews();
		if (views.empty() || !views.front()->mapped()) return false;
		auto* view = dynamic_cast<XwaylandView*>(views.front());
		require(view, "Xwayland view");
		wlr_box layout{};
		wlr_output_layout_get_box(server.outputLayout(), nullptr, &layout);
		wlr_touch device{};
		static const wlr_touch_impl impl{"test-touch"};
		wlr_touch_init(&device, &impl, "test-touch");
		auto touch = Touch::create(server, &device.base);
		auto& bridge = server.eisServer()->bridge();
		Input local{server, device, false, layout, bridge};
		Input remote{server, device, true, layout, bridge};
		exercise(local, remote, *view, events, client);
		exercise(remote, local, *view, events, client);

		server.setLockAfterScreenOff(false, 0);
		const auto& node = view->sceneTree()->node;
		const int x = node.x + view->geometry().width - 120;
		const int y = node.y + 20;
		remote.down(x, y);
		require(server.powerManager().setScreenOff(true), "turn screen off");
		remote.up();
		require(server.powerManager().screenOff(), "stale up must not wake");
		remote.down(x, y);
		remote.up();
		require(!server.powerManager().screenOff() && !view->minimized(),
			"wake-only touch must not minimize");
		client.expectCloses(server, true, "screen off and wake", 0);
		touch.reset();
		wlr_touch_finish(&device);
		passed = true;
		return true;
	}
};
}

int main() {
	wlr_log_init(WLR_INFO, nullptr);
	require(std::getenv("WLR_BACKENDS") && std::string_view{std::getenv("WLR_BACKENDS")} == "headless",
		"run through TitlebarHandlers.sh");
	auto server = pane::Server::create();
	require(server && server->xwayland(), "headless server with Xwayland");
	Test test{*server, nullptr, {}, {}, {}};
	auto* logger = wl_display_add_protocol_logger(server->display(), logTouch, &test.events);
	test.timer = wl_event_loop_add_timer(server->eventLoop(), Test::tick, &test);
	require(logger && test.timer && wl_event_source_timer_update(test.timer, 20) == 0, "test setup");
	require(server->run() && test.passed, "all handler checks completed");
	wl_event_source_remove(test.timer);
	wl_protocol_logger_destroy(logger);
	xcb_disconnect(test.client.connection);
}
