// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <spa/utils/hook.h>

struct pw_stream;
struct spa_pod;

namespace pane::portal {

class PipeWireContext;

// Publishes captured RGBA/BGRA video frames onto a PipeWire source node and
// exposes its node ID for org.freedesktop.impl.portal.ScreenCast.
class PipeWireStream final {
public:
	static std::unique_ptr<PipeWireStream> create(PipeWireContext& context,
		const std::string& label, std::uint32_t width, std::uint32_t height,
		bool hasAlpha);
	~PipeWireStream();

	PipeWireStream(const PipeWireStream&) = delete;
	PipeWireStream& operator=(const PipeWireStream&) = delete;

	[[nodiscard]] std::uint32_t nodeId() const noexcept { return nodeId_; }
	[[nodiscard]] std::uint32_t width() const noexcept { return width_; }
	[[nodiscard]] std::uint32_t height() const noexcept { return height_; }

	void pushFrame(const std::uint8_t* pixels, std::uint32_t width,
		std::uint32_t height, std::uint32_t stride, bool hasAlpha);

private:
	PipeWireStream(PipeWireContext& context, std::uint32_t width,
		std::uint32_t height, bool hasAlpha) noexcept;
	bool initialize(const std::string& label);
	void updateFormatParamsLocked();
	bool queueFrameLocked(const std::uint8_t* pixels, std::uint32_t stride);

	static void onStateChanged(
		void* data, int oldState, int newState, const char* error);
	static void onParamChanged(
		void* data, std::uint32_t id, const spa_pod* param);

	PipeWireContext& context_;
	pw_stream* stream_{};
	spa_hook listener_{};
	std::uint32_t nodeId_{};
	std::uint32_t width_{};
	std::uint32_t height_{};
	bool hasAlpha_{true};
	bool streaming_{false};
	std::vector<std::uint8_t> pendingFrame_;
	std::uint32_t pendingStride_{};
};

} // namespace pane::portal
