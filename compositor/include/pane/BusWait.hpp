// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <sys/types.h>

namespace pane {

// Blocks until a well-known bus name has an owner, or the timeout
// (milliseconds) expires. Opens its own throwaway user-bus connection,
// so it works before the compositor event loop runs. Returns false on
// timeout and when no user bus exists at all.
bool waitForBusName(const char* name, int timeoutMs);

// PID owning a bus name, or -1 when unknown (no bus, no owner, or the
// query fails).
pid_t busNameOwnerPid(const char* name);

// True when the process executable basename matches. Never kills.
bool executableMatches(pid_t pid, const char* expectedName);

// Terminates a process (SIGTERM, escalating to SIGKILL) and waits until
// it is gone or the timeout (milliseconds) expires. An already-gone
// process succeeds immediately. Refuses non-positive and own PIDs.
bool terminateProcess(pid_t pid, int timeoutMs);

// Frees a well-known bus name for a fresh owner: while it is owned,
// verifies the owner really is expectedExecutable and terminates it,
// then waits for the release. Returns true once the name is free.
// Foreign owners are never touched: returns false instead.
bool reclaimBusName(
	const char* name, const char* expectedExecutable, int timeoutMs);

} // namespace pane
