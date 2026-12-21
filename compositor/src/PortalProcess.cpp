// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/PortalProcess.hpp"

namespace pane {

PortalProcess::PortalProcess(Server& server) noexcept
	: ChildProcess{server, "Pane Portal", "PANE_PORTAL_EXECUTABLE",
		  "pane-portal"} {}

std::unique_ptr<PortalProcess> PortalProcess::create(Server& server) {
	auto process =
		std::unique_ptr<PortalProcess>{new PortalProcess{server}};
	return process->initialize() ? std::move(process) : nullptr;
}

} // namespace pane
