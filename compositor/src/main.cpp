// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <cstdlib>

int main() {
	wlr_log_init(WLR_DEBUG, nullptr);
	auto server = pane::Server::create();
	if (!server) {
		wlr_log(WLR_ERROR, "Failed to create PaneCompositor");
		return EXIT_FAILURE;
	}
	return server->run() ? EXIT_SUCCESS : EXIT_FAILURE;
}
