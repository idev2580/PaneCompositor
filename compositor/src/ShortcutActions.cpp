// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/ShortcutActions.hpp"

#include "pane/Server.hpp"
#include "pane/View.hpp"
#include "pane/Wlroots.hpp"

namespace pane {
namespace {
void placeFocused(Server& server, std::optional<SnapSide> side) {
	auto* view = server.viewForSurface(server.seat()->keyboard_state.focused_surface);
	if (!view || !view->mapped() || view->fullscreenScheduled()) return;
	const auto& node = view->sceneTree()->node;
	const auto box = view->geometry();
	auto* output = wlr_output_layout_output_at(server.outputLayout(),
		node.x + box.width / 2, node.y + box.height / 2);
	if (!output) output = wlr_output_layout_get_center_output(server.outputLayout());
	if (!output) return;
	if (side) view->snap(output, *side);
	else view->maximize(output);
}
} // namespace

std::vector<ShortcutAction> shortcutActions() {
	return {
		{"window.tile_left", "Snap left", {"Ctrl+Super+Left"},
			[](Server& s) { placeFocused(s, SnapSide::Left); }},
		{"window.tile_right", "Snap right", {"Ctrl+Super+Right"},
			[](Server& s) { placeFocused(s, SnapSide::Right); }},
		{"window.maximize", "Maximize window", {"Ctrl+Super+Up"},
			[](Server& s) { placeFocused(s, std::nullopt); }},
		{"session.lock", "Lock the screen", {"Super+l"},
			[](Server& s) { s.lockSession(); }},
		{"screenshot.full", "Take full screenshot", {"Print"},
			[](Server& s) { s.takeScreenshot(); }},
		{"launcher.toggle", "Open or close the launcher", {"Super"},
			[](Server& server) { server.toggleLauncher(); }},
		{"window.focus_next", "Focus the next window", {"Alt+F1"},
			[](Server& server) {
				View* current = server.viewForSurface(
					server.seat()->keyboard_state.focused_surface);
				server.focusNext(current);
			}},
		{"audio.volume_up", "Volume up", {"XF86AudioRaiseVolume"},
			[](Server& server) { server.emitMediaKey("volume_up"); }},
		{"audio.volume_down", "Volume down", {"XF86AudioLowerVolume"},
			[](Server& server) { server.emitMediaKey("volume_down"); }},
		{"audio.mute", "Mute audio", {"XF86AudioMute"},
			[](Server& server) { server.emitMediaKey("volume_mute"); }},
		{"brightness.up", "Brightness up", {"XF86MonBrightnessUp"},
			[](Server& server) { server.emitMediaKey("brightness_up"); }},
		{"brightness.down", "Brightness down", {"XF86MonBrightnessDown"},
			[](Server& server) { server.emitMediaKey("brightness_down"); }},
		{"session.quit", "Quit the compositor", {"Alt+Escape"},
			[](Server& server) { server.terminate(); }},
	};
}

} // namespace pane
