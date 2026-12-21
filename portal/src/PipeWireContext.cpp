// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/portal/PipeWireContext.hpp"

#include <QDebug>

#include <pipewire/pipewire.h>

namespace pane::portal {

PipeWireContext::PipeWireContext() = default;

bool PipeWireContext::initialize() {
	if (initialized_) {
		return core_ != nullptr;
	}
	pw_init(nullptr, nullptr);
	initialized_ = true;

	loop_ = pw_thread_loop_new("pane-portal-pw", nullptr);
	if (!loop_) {
		qWarning() << "PipeWire: pw_thread_loop_new failed";
		return false;
	}
	context_ = pw_context_new(pw_thread_loop_get_loop(loop_), nullptr, 0);
	if (!context_) {
		qWarning() << "PipeWire: pw_context_new failed";
		return false;
	}
	if (pw_thread_loop_start(loop_) < 0) {
		qWarning() << "PipeWire: pw_thread_loop_start failed";
		return false;
	}
	pw_thread_loop_lock(loop_);
	core_ = pw_context_connect(context_, nullptr, 0);
	pw_thread_loop_unlock(loop_);
	if (!core_) {
		qWarning() << "PipeWire: could not connect to PipeWire daemon";
		return false;
	}
	qInfo() << "PipeWire: connected for ScreenCast streaming";
	return true;
}

PipeWireContext::~PipeWireContext() {
	if (loop_) {
		pw_thread_loop_lock(loop_);
		if (core_) {
			pw_core_disconnect(core_);
			core_ = nullptr;
		}
		if (context_) {
			pw_context_destroy(context_);
			context_ = nullptr;
		}
		pw_thread_loop_unlock(loop_);
		pw_thread_loop_stop(loop_);
		pw_thread_loop_destroy(loop_);
		loop_ = nullptr;
	}
	if (initialized_) {
		pw_deinit();
		initialized_ = false;
	}
}

int PipeWireContext::openRemoteFd() {
	if (!loop_ || !context_) {
		return -1;
	}
	pw_thread_loop_lock(loop_);
	pw_core* remote = pw_context_connect(context_, nullptr, 0);
	int fd = -1;
	if (remote) {
		fd = pw_core_steal_fd(remote);
	}
	pw_thread_loop_unlock(loop_);
	return fd;
}

} // namespace pane::portal
