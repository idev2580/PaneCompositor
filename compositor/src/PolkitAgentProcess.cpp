// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/PolkitAgentProcess.hpp"

namespace pane {

PolkitAgentProcess::PolkitAgentProcess(Server& server) noexcept
	: ChildProcess{server, "Pane Polkit Agent",
		  "PANE_POLKIT_AGENT_EXECUTABLE", "pane-polkit-agent"} {}

std::unique_ptr<PolkitAgentProcess> PolkitAgentProcess::create(
	Server& server) {
	auto process = std::unique_ptr<PolkitAgentProcess>{
		new PolkitAgentProcess{server}};
	return process->initialize() ? std::move(process) : nullptr;
}

} // namespace pane
