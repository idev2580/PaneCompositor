// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/ShellProcess.hpp"

namespace pane {

ShellProcess::ShellProcess(Server& server) noexcept
	: ChildProcess{server, "Pane Shell", "PANE_SHELL_EXECUTABLE",
		  "pane-shell"} {}

std::unique_ptr<ShellProcess> ShellProcess::create(Server& server) {
	auto process = std::unique_ptr<ShellProcess>{new ShellProcess{server}};
	return process->initialize() ? std::move(process) : nullptr;
}

} // namespace pane
