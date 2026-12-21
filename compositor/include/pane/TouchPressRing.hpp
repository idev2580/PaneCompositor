// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

struct wlr_seat_client;

namespace pane {

// Recent touch-downs keyed by the seat serial the client must quote back
// in xdg move/resize requests (the Wayland Book documents the serial as
// the token associating a request with its input event). The compositor
// uses a hit to tell touch-initiated grabs apart from pointer ones and
// to anchor the grab at the finger position instead of the stale cursor
// position. Pure value type, no wlroots calls, so it unit-tests alone.
class TouchPressRing final {
public:
	static constexpr std::size_t capacity = 8;

	TouchPressRing() noexcept = default;

	TouchPressRing(const TouchPressRing&) = delete;
	TouchPressRing& operator=(const TouchPressRing&) = delete;

	void remember(std::uint32_t serial, wlr_seat_client* client,
		std::int32_t seatId, double lx, double ly) noexcept;
	[[nodiscard]] bool lookup(std::uint32_t serial, wlr_seat_client* client,
		double& lx, double& ly, std::int32_t& seatId) const noexcept;

private:
	struct Press {
		std::uint32_t serial{};
		wlr_seat_client* client{};
		std::int32_t seatId{};
		double lx{};
		double ly{};
	};

	std::array<Press, capacity> presses_{};
	std::size_t next_{};
};

} // namespace pane
