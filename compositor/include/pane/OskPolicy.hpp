// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <optional>
#include <string_view>

namespace pane {

// Policy governing when the on-screen keyboard (`pane-osk`) is visible.
enum class OskMode {
	Disabled, // Never shown.
	Auto,     // Shown on text input only when no physical keyboard is present.
	Enabled,  // Shown on text input even when a physical keyboard is present.
	Pinned,   // Kept visible continuously regardless of text input state.
};

[[nodiscard]] std::optional<OskMode> parseOskMode(std::string_view value) noexcept;
[[nodiscard]] std::string_view oskModeName(OskMode mode) noexcept;
[[nodiscard]] bool shouldShowOsk(OskMode mode, bool hasPhysicalKeyboard,
	bool textInputActive) noexcept;

} // namespace pane
