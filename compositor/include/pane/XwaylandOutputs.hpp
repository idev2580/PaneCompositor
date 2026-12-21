// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <cstdint>
#include <list>
#include <memory>

struct wl_client;
struct wl_global;
struct wl_listener;
struct wl_resource;

namespace pane {

class Server;

// The xdg-output global that only the Xwayland client sees.
//
// Xwayland lays out its X11 screen from the xdg-output logical position and
// size of every output (Xwayland hw/xwayland/xwayland-output.c: with
// xdg-output, wl_output's pixel size is not used). This global reports the
// layout geometry multiplied by `scale`, so one X11 pixel is 1/scale layout
// pixels. Everything else keeps getting wlroots' wlr_xdg_output_manager_v1;
// XwaylandManager's global filter hides each global from the other side.
class XwaylandOutputs final {
public:
	static std::unique_ptr<XwaylandOutputs> create(Server& server,
		double scale);
	~XwaylandOutputs();

	XwaylandOutputs(const XwaylandOutputs&) = delete;
	XwaylandOutputs& operator=(const XwaylandOutputs&) = delete;

	[[nodiscard]] wl_global* global() const noexcept { return global_; }
	// Sets the factor and resends every output when it changed.
	void setScale(double scale);
	// Resends every output (layout change).
	void update();

private:
	struct Item;

	XwaylandOutputs(Server& server, double scale) noexcept;
	void send(Item& item, bool initial);
	void remove(Item& item);

	static void bind(wl_client* client, void* data, std::uint32_t version,
		std::uint32_t id);
	static void handleManagerDestroy(wl_client* client, wl_resource* resource);
	static void handleManagerResourceDestroy(wl_resource* resource);
	static void handleGetXdgOutput(wl_client* client, wl_resource* resource,
		std::uint32_t id, wl_resource* outputResource);
	static void handleOutputDestroy(wl_client* client, wl_resource* resource);
	static void handleOutputResourceDestroy(wl_resource* resource);
	static void handleWlOutputDestroy(wl_listener* listener, void* data);

	Server& server_;
	double scale_{1.0};
	wl_global* global_{};
	std::list<std::unique_ptr<Item>> items_;
	// Bound manager resources: their user data points here until this
	// object goes away.
	std::list<wl_resource*> managers_;
};

} // namespace pane
