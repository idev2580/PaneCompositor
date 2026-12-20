#include "pane/ShortcutActions.hpp"

#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

namespace pane {

std::vector<ShortcutAction> shortcutActions() {
	return {
		{"launcher.toggle", "Open or close the launcher", {"Super"},
			[](Server& server) { server.toggleLauncher(); }},
		{"window.focus_next", "Focus the next window", {"Alt+F1"},
			[](Server& server) {
				View* current = server.viewForSurface(
					server.seat()->keyboard_state.focused_surface);
				server.focusNext(current);
			}},
		{"session.quit", "Quit the compositor", {"Alt+Escape"},
			[](Server& server) { server.terminate(); }},
	};
}

} // namespace pane
