// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/ChildProcess.hpp"

#include <memory>

namespace pane {

class Server;

class ShellProcess final : public ChildProcess {
public:
	static std::unique_ptr<ShellProcess> create(Server& server);

private:
	explicit ShellProcess(Server& server) noexcept;
};

} // namespace pane
