// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/ChildProcess.hpp"

#include <memory>

namespace pane {

class Server;

// pane-polkit-agent, the polkit authentication agent of the session
// (docs/design/PolkitAgent.md). Started after the shell and stopped with
// the compositor. Unlike the settings daemon it is not required: if it
// fails to start, actions that need authentication are refused but the
// session keeps running.
class PolkitAgentProcess final : public ChildProcess {
public:
	static std::unique_ptr<PolkitAgentProcess> create(Server& server);

private:
	explicit PolkitAgentProcess(Server& server) noexcept;
};

} // namespace pane
