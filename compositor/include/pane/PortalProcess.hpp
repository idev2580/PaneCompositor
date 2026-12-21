// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/ChildProcess.hpp"

#include <memory>

namespace pane {

class Server;

// Runs the sibling pane-portal helper (org.freedesktop.impl.portal.desktop.pane
// and org.pane.Portal.Sessions) and reaps it on compositor exit.
class PortalProcess final : public ChildProcess {
public:
	static std::unique_ptr<PortalProcess> create(Server& server);

private:
	explicit PortalProcess(Server& server) noexcept;
};

} // namespace pane
