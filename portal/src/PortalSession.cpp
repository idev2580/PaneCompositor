// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/portal/PortalSession.hpp"

#include "pane/portal/SessionManager.hpp"
#include "pane/portal/WaylandCaptureClient.hpp"

#include <QDBusConnection>

#include <unistd.h>

namespace pane::portal {

PortalSession::PortalSession(SessionManager& manager,
	const QDBusObjectPath& handle, QString appId, bool isRemoteDesktop,
	QObject* parent)
	: QObject{parent},
	  manager_{manager},
	  handle_{handle},
	  appId_{std::move(appId)},
	  isRemoteDesktop_{isRemoteDesktop} {
	if (!handle_.path().isEmpty()) {
		registered_ = QDBusConnection::sessionBus().registerObject(
			handle_.path(), this,
			QDBusConnection::ExportAllSlots |
				QDBusConnection::ExportAllSignals |
				QDBusConnection::ExportAllProperties);
	}
}

PortalSession::~PortalSession() {
	releaseResources();
	if (registered_) {
		QDBusConnection::sessionBus().unregisterObject(handle_.path());
		registered_ = false;
	}
}

void PortalSession::markStarted() {
	started_ = true;
}

void PortalSession::releaseResources() {
	if (pendingEisFd >= 0) {
		::close(pendingEisFd);
		pendingEisFd = -1;
	}
	if (!eisSessionId.isEmpty()) {
		const QString id = eisSessionId;
		eisSessionId.clear();
		manager_.closeCompositorEisSession(id);
	}
	for (auto& binding : streams) {
		if (binding.captureId != 0U) {
			manager_.captureClient().stopStream(binding.captureId);
			binding.captureId = 0U;
		}
		binding.pipewire.reset();
	}
	streams.clear();
}

void PortalSession::Close() {
	if (closed_) {
		return;
	}
	closed_ = true;
	releaseResources();
	manager_.removeSession(handle_.path());
}

void PortalSession::closeFromHost() {
	if (closed_) {
		return;
	}
	closed_ = true;
	releaseResources();
	Q_EMIT Closed();
	manager_.removeSession(handle_.path());
}

ScreenCastStreamList PortalSession::streamInfoList() const {
	ScreenCastStreamList list;
	for (const auto& binding : streams) {
		if (!binding.pipewire || binding.pipewire->nodeId() == 0U) {
			continue;
		}
		ScreenCastStreamInfo info;
		info.nodeId = binding.pipewire->nodeId();
		QVariantMap props;
		props.insert(QStringLiteral("source_type"),
			binding.sourceKind == QStringLiteral("window")
				? ScreenCastSourceType::Window
				: ScreenCastSourceType::Monitor);
		props.insert(QStringLiteral("size"),
			QVariant::fromValue(PortalIntPair{
				static_cast<std::int32_t>(binding.pipewire->width()),
				static_cast<std::int32_t>(binding.pipewire->height())}));
		if (binding.sourceKind != QStringLiteral("window")) {
			for (const OutputDescriptor& out :
				manager_.captureClient().outputs()) {
				if (binding.sourceTarget.isEmpty() ||
						out.name == binding.sourceTarget) {
					props.insert(QStringLiteral("position"),
						QVariant::fromValue(PortalIntPair{out.x, out.y}));
					break;
				}
			}
		}
		if (!binding.sourceTarget.isEmpty()) {
			props.insert(QStringLiteral("mapping_id"), binding.sourceTarget);
		}
		info.properties = props;
		list.append(info);
	}
	return list;
}

QVariantMap PortalSession::summary() const {
	QVariantMap map;
	map.insert(QStringLiteral("id"), handle_.path());
	map.insert(QStringLiteral("app_id"), appId_);
	map.insert(QStringLiteral("screencast"), !streams.empty());
	map.insert(QStringLiteral("remote_desktop"), grantedDevices != 0U);
	map.insert(QStringLiteral("devices"), grantedDevices);
	QStringList labels;
	for (const auto& binding : streams) {
		labels.append(binding.sourceLabel.isEmpty() ? binding.sourceTarget
													: binding.sourceLabel);
	}
	map.insert(QStringLiteral("sources"), labels);
	return map;
}

} // namespace pane::portal
