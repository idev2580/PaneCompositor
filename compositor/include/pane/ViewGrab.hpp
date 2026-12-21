// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/Cursor.hpp"

#include <cstdint>

struct wlr_seat_client;

namespace pane {

class Server;
class View;

// Starts the move/resize grab a client asked for (xdg_toplevel.move/resize
// or X11 _NET_WM_MOVERESIZE), deciding whether a finger or the pointer drives
// it. `seat` is the requesting client's seat client and `serial` the input
// serial it quoted (0 when the protocol carries none, as in X11).
//
// Defined in XdgView.cpp, next to the xdg request handling it grew out of,
// so both window kinds share one touch/pointer decision.
void beginViewRequestGrab(Server& server, View& view, wlr_seat_client* seat,
	std::uint32_t serial, CursorMode mode, std::uint32_t edges);

} // namespace pane
