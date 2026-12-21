// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/portal/PipeWireStream.hpp"
#include "pane/portal/PortalTypes.hpp"

#include <QDBusObjectPath>
#include <QList>
#include <QObject>
#include <QString>
#include <QVariantMap>

#include <cstdint>
#include <memory>
#include <vector>

namespace pane::portal {

class SessionManager;

// Exported at a client's session_handle (org.freedesktop.impl.portal.Session).
// Shared seamlessly between ScreenCast and RemoteDesktop when a client combines
// both in one session (RemoteDesktop.CreateSession -> ScreenCast.SelectSources
// -> RemoteDesktop.Start).
class PortalSession final : public QObject {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.Session")
	Q_PROPERTY(uint version READ version CONSTANT)

public:
	struct StreamBinding {
		QString sourceKind;   // "monitor" or "window"
		QString sourceTarget; // output name or toplevel identifier
		QString sourceLabel;
		PortalIntPair logicalSize{};
		std::uint64_t captureId{};
		std::unique_ptr<PipeWireStream> pipewire;
	};

	PortalSession(SessionManager& manager, const QDBusObjectPath& handle,
		QString appId, bool isRemoteDesktop, QObject* parent = nullptr);
	~PortalSession() override;

	[[nodiscard]] uint version() const { return 1U; }
	[[nodiscard]] const QDBusObjectPath& handle() const noexcept {
		return handle_;
	}
	[[nodiscard]] QString id() const { return handle_.path(); }
	[[nodiscard]] const QString& appId() const noexcept { return appId_; }
	[[nodiscard]] bool isRemoteDesktop() const noexcept {
		return isRemoteDesktop_;
	}
	[[nodiscard]] bool isStarted() const noexcept { return started_; }
	[[nodiscard]] bool isClosed() const noexcept { return closed_; }

	// ScreenCast selection state (set by SelectSources).
	bool screenCastSelected{};
	std::uint32_t requestedSourceTypes{ScreenCastSourceType::Monitor};
	bool allowMultipleSources{};
	std::uint32_t requestedCursorMode{ScreenCastCursorMode::Hidden};
	std::uint32_t screenCastPersistMode{};
	QString screenCastRestoreToken;

	// RemoteDesktop selection state (set by SelectDevices).
	bool remoteDesktopSelected{};
	std::uint32_t requestedDevices{RemoteDeviceMask::All};
	std::uint32_t grantedDevices{};
	std::uint32_t remotePersistMode{};
	QString remoteRestoreToken;

	// Active runtime resources.
	QString eisSessionId;
	int pendingEisFd{-1};
	std::vector<StreamBinding> streams;

	void markStarted();
	void closeFromHost();
	[[nodiscard]] ScreenCastStreamList streamInfoList() const;
	[[nodiscard]] QVariantMap summary() const;

public Q_SLOTS:
	void Close();

Q_SIGNALS:
	void Closed();

private:
	void releaseResources();

	SessionManager& manager_;
	QDBusObjectPath handle_;
	QString appId_;
	bool isRemoteDesktop_{};
	bool started_{};
	bool closed_{};
	bool registered_{};
};

} // namespace pane::portal
