// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/portal/PipeWireContext.hpp"
#include "pane/portal/PortalSession.hpp"
#include "pane/portal/PortalTypes.hpp"
#include "pane/portal/RestoreTokenStore.hpp"
#include "pane/portal/WaylandCaptureClient.hpp"

#include <QDBusObjectPath>
#include <QMap>
#include <QObject>
#include <QString>

#include <cstdint>

namespace pane::portal {

// Central coordinator for pane-portal: owns active PortalSessions, the
// RestoreTokenStore, PipeWireContext, WaylandCaptureClient, and bridges
// D-Bus calls to org.pane.Compositor.RemoteInput / Windows / Screenshot.
class SessionManager final : public QObject {
	Q_OBJECT

public:
	explicit SessionManager(QString tokenFilePath = RestoreTokenStore::defaultFilePath(),
		QObject* parent = nullptr);
	~SessionManager() override;

	bool initializeRuntime();

	[[nodiscard]] PipeWireContext& pipewire() noexcept { return pipewire_; }
	[[nodiscard]] WaylandCaptureClient& captureClient() noexcept {
		return capture_;
	}
	[[nodiscard]] RestoreTokenStore& tokenStore() noexcept { return tokens_; }

	PortalSession* createSession(const QDBusObjectPath& handle,
		const QString& appId, bool isRemoteDesktop);
	[[nodiscard]] PortalSession* findSession(const QString& path) const;
	void removeSession(const QString& path);

	bool startCaptureForSession(PortalSession& session,
		const QString& sourceKind, const QString& target, const QString& label);
	bool openCompositorEisSession(PortalSession& session, std::uint32_t devices);
	void closeCompositorEisSession(const QString& eisSessionId);
	void notifySessionStarted(PortalSession& session);

	// Legacy RemoteDesktop Notify* relays to org.pane.Compositor.RemoteInput.
	void relayPointerMotion(const QString& eisId, double dx, double dy);
	void relayPointerMotionAbsolute(
		const QString& eisId, const QString& output, double x, double y);
	void relayPointerButton(
		const QString& eisId, std::int32_t button, std::uint32_t state);
	void relayPointerAxis(const QString& eisId, double dx, double dy);
	void relayPointerAxisDiscrete(
		const QString& eisId, std::uint32_t axis, std::int32_t steps);
	void relayKeyboardKeycode(
		const QString& eisId, std::int32_t keycode, std::uint32_t state);
	void relayKeyboardKeysym(
		const QString& eisId, std::int32_t keysym, std::uint32_t state);
	void relayTouchDown(const QString& eisId, const QString& output,
		std::uint32_t slot, double x, double y);
	void relayTouchMotion(const QString& eisId, const QString& output,
		std::uint32_t slot, double x, double y);
	void relayTouchUp(const QString& eisId, std::uint32_t slot);

	// Active session management for TopBar (org.pane.Portal.Sessions).
	[[nodiscard]] VariantMapList activeSessionSummaries() const;
	bool stopSession(const QString& id);
	bool stopAllSessions();

Q_SIGNALS:
	void activeSessionsChanged();

private:
	PipeWireContext pipewire_;
	WaylandCaptureClient capture_;
	RestoreTokenStore tokens_;
	QMap<QString, PortalSession*> sessions_;
};

} // namespace pane::portal
