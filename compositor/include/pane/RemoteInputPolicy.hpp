// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <cstdint>

namespace pane {

// Portal RemoteDesktop device-type bitmask (org.freedesktop.portal.RemoteDesktop).
namespace RemoteDeviceType {
inline constexpr std::uint32_t Keyboard = 1U << 0;
inline constexpr std::uint32_t Pointer = 1U << 1;
inline constexpr std::uint32_t Touch = 1U << 2;
inline constexpr std::uint32_t All = Keyboard | Pointer | Touch;
} // namespace RemoteDeviceType

namespace remote_input {

[[nodiscard]] std::uint32_t sanitizeDeviceMask(
	std::uint32_t devices) noexcept;
[[nodiscard]] bool resolveOutputPoint(double localX, double localY, int outX,
	int outY, int outW, int outH, double& layoutX, double& layoutY) noexcept;

} // namespace remote_input

} // namespace pane
