// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <memory>

namespace pane {

class Server;

// Test-mode flag for headless testing without physical input devices
// (PANE_TEST_INPUT=1). Virtual keyboard and virtual pointer protocols are
// always exposed to unsandboxed clients (restricted from sandboxed clients
// by SecurityContext); this marker keeps pointer and keyboard capabilities
// advertised on the seat even when temporary test tools disconnect.
class TestInput final {
public:
	// Returns nullptr when PANE_TEST_INPUT is not 1.
	static std::unique_ptr<TestInput> create(Server& server);
	~TestInput() = default;

	TestInput(const TestInput&) = delete;
	TestInput& operator=(const TestInput&) = delete;

private:
	TestInput() noexcept = default;
};

} // namespace pane
