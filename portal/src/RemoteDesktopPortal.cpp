// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/portal/RemoteDesktopPortal.hpp"

#include "pane/portal/ConsentDialogController.hpp"
#include "pane/portal/PortalRequest.hpp"
#include "pane/portal/PortalSession.hpp"
#include "pane/portal/PortalTypes.hpp"
#include "pane/portal/SessionManager.hpp"
#include "pane/portal/WaylandCaptureClient.hpp"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDebug>

#include <unistd.h>

namespace pane::portal {
namespace {

void sendReply(
	const QDBusMessage& message, std::uint32_t response, const QVariantMap& res) {
	QDBusConnection::sessionBus().send(
		message.createReply(QVariantList{response, res}));
}

QVariantList monitorChoices(const WaylandCaptureClient& capture) {
	QVariantList list;
	for (const OutputDescriptor& out : capture.outputs()) {
		QVariantMap item;
		item.insert(QStringLiteral("id"), out.name);
		item.insert(QStringLiteral("label"),
			QStringLiteral("%1 (%2x%3)")
				.arg(out.name.isEmpty() ? QStringLiteral("Display") : out.name)
				.arg(out.width)
				.arg(out.height));
		list.append(item);
	}
	return list;
}

QVariantList windowChoices(const WaylandCaptureClient& capture) {
	QVariantList list;
	for (const ToplevelDescriptor& top : capture.toplevels()) {
		QVariantMap item;
		item.insert(QStringLiteral("id"), top.identifier);
		item.insert(QStringLiteral("appId"), top.appId);
		item.insert(QStringLiteral("label"),
			top.title.isEmpty()
				? (top.appId.isEmpty() ? top.identifier : top.appId)
				: top.title);
		list.append(item);
	}
	return list;
}

} // namespace

RemoteDesktopPortal::RemoteDesktopPortal(SessionManager& sessions,
	ConsentDialogController& consent, QObject* parent)
	: QDBusAbstractAdaptor{parent}, sessions_{sessions}, consent_{consent} {}

QString RemoteDesktopPortal::extractRestoreToken(const QVariantMap& options) {
	if (options.contains(QStringLiteral("restore_token"))) {
		return options.value(QStringLiteral("restore_token")).toString();
	}
	if (options.contains(QStringLiteral("restore_data"))) {
		const QVariant raw = options.value(QStringLiteral("restore_data"));
		if (raw.canConvert<QDBusArgument>()) {
			PortalRestoreData rd;
			raw.value<QDBusArgument>() >> rd;
			if (rd.vendor == QStringLiteral("Pane") && rd.version == 1U) {
				return rd.data.variant().toString();
			}
		} else if (raw.canConvert<PortalRestoreData>()) {
			const auto rd = raw.value<PortalRestoreData>();
			if (rd.vendor == QStringLiteral("Pane") && rd.version == 1U) {
				return rd.data.variant().toString();
			}
		}
	}
	return {};
}

uint RemoteDesktopPortal::CreateSession(const QDBusObjectPath& handle,
	const QDBusObjectPath& sessionHandle, const QString& appId,
	const QVariantMap& options, QVariantMap& results) {
	static_cast<void>(handle);
	static_cast<void>(options);
	PortalSession* session =
		sessions_.createSession(sessionHandle, appId, true);
	if (!session) {
		return PortalResponse::Failed;
	}
	results.insert(QStringLiteral("session"), session->id());
	results.insert(QStringLiteral("session_id"), session->id());
	return PortalResponse::Success;
}

uint RemoteDesktopPortal::SelectDevices(const QDBusObjectPath& handle,
	const QDBusObjectPath& sessionHandle, const QString& appId,
	const QVariantMap& options, QVariantMap& results) {
	static_cast<void>(handle);
	static_cast<void>(appId);
	static_cast<void>(results);
	PortalSession* session = sessions_.findSession(sessionHandle.path());
	if (!session) {
		return PortalResponse::Failed;
	}
	session->remoteDesktopSelected = true;
	session->requestedDevices =
		options.value(QStringLiteral("types"), RemoteDeviceMask::All).toUInt() &
		RemoteDeviceMask::All;
	session->remotePersistMode =
		options.value(QStringLiteral("persist_mode"), 0U).toUInt();
	session->remoteRestoreToken = extractRestoreToken(options);
	return PortalResponse::Success;
}

uint RemoteDesktopPortal::Start(const QDBusObjectPath& handle,
	const QDBusObjectPath& sessionHandle, const QString& appId,
	const QString& parentWindow, const QVariantMap& options,
	const QDBusMessage& message, QVariantMap& results) {
	static_cast<void>(parentWindow);
	static_cast<void>(results);
	message.setDelayedReply(true);

	PortalSession* session = sessions_.findSession(sessionHandle.path());
	if (!session) {
		sendReply(message, PortalResponse::Failed, {});
		return PortalResponse::Failed;
	}
	const std::uint32_t startPersist = options.contains(
		QStringLiteral("persist_mode"))
		? options.value(QStringLiteral("persist_mode")).toUInt()
		: session->remotePersistMode;

	auto finishStart = [this, message, sessionPath = sessionHandle.path(),
						   appId, startPersist](std::uint32_t grantedDevices,
						   bool withCast, const QString& kind,
						   const QString& target, const QString& label,
						   bool remember) {
		PortalSession* live = sessions_.findSession(sessionPath);
		if (!live) {
			sendReply(message, PortalResponse::Failed, {});
			return;
		}
		if (grantedDevices != 0U &&
				!sessions_.openCompositorEisSession(*live, grantedDevices)) {
			sendReply(message, PortalResponse::Failed, {});
			return;
		}
		if (withCast &&
				!sessions_.startCaptureForSession(*live, kind, target, label)) {
			sendReply(message, PortalResponse::Failed, {});
			return;
		}
		qInfo() << "RemoteDesktop started: devices" << live->grantedDevices
				<< "screencast" << withCast;
		sessions_.notifySessionStarted(*live);
		QVariantMap out;
		out.insert(QStringLiteral("devices"), live->grantedDevices);
		out.insert(QStringLiteral("clipboard_enabled"), false);
		if (withCast) {
			out.insert(QStringLiteral("streams"),
				QVariant::fromValue(live->streamInfoList()));
		}
		const std::uint32_t effectivePersist = remember ? startPersist : 0U;
		if (effectivePersist != 0U) {
			RestoreTokenEntry entry;
			entry.appId = appId;
			entry.persistMode = effectivePersist;
			entry.devices = live->grantedDevices;
			entry.hasScreenCast = withCast;
			entry.sourceKind = kind;
			entry.sourceTarget = target;
			entry.cursorMode = live->requestedCursorMode;
			const QString tok = sessions_.tokenStore().issueToken(entry);
			if (!tok.isEmpty()) {
				out.insert(QStringLiteral("restore_data"),
					QVariant::fromValue(PortalRestoreData{
						QStringLiteral("Pane"), 1U, QDBusVariant{tok}}));
				out.insert(QStringLiteral("restore_token"), tok);
			}
		}
		sendReply(message, PortalResponse::Success, out);
	};

	// Fast path: valid restore_token restores both devices and ScreenCast.
	if (const auto restored = sessions_.tokenStore().lookup(
			session->remoteRestoreToken, appId);
			restored) {
		const std::uint32_t restoredDevices =
			restored->devices & session->requestedDevices;
		const bool canCast =
			!session->screenCastSelected || restored->hasScreenCast;
		if (restoredDevices != 0U && canCast) {
			finishStart(restoredDevices, session->screenCastSelected,
				restored->sourceKind, restored->sourceTarget,
				restored->sourceTarget, startPersist != 0U);
			return PortalResponse::Success;
		}
	}

	auto* request = new PortalRequest{
		handle, [this]() { consent_.cancel(); }, this};
	ConsentPrompt prompt;
	prompt.mode = QStringLiteral("remotedesktop");
	prompt.appId = appId;
	prompt.askRemoteDesktop = true;
	prompt.requestedDevices = session->requestedDevices;
	prompt.askScreenCast = session->screenCastSelected;
	prompt.allowMonitors =
		(session->requestedSourceTypes & ScreenCastSourceType::Monitor) != 0U;
	prompt.allowWindows =
		(session->requestedSourceTypes & ScreenCastSourceType::Window) != 0U;
	prompt.allowPersist = startPersist != 0U;
	if (prompt.askScreenCast) {
		prompt.monitors = monitorChoices(sessions_.captureClient());
		prompt.windows = windowChoices(sessions_.captureClient());
	}

	const bool wantCast = session->screenCastSelected;
	if (!consent_.startPrompt(prompt,
			[message, request, wantCast, finishStart](const ConsentResult& res) {
				request->deleteLater();
				if (!res.accepted) {
					sendReply(message, PortalResponse::Cancelled, {});
					return;
				}
				finishStart(res.grantedDevices, wantCast, res.sourceKind,
					res.sourceTarget, res.sourceLabel, res.rememberPermission);
			})) {
		request->deleteLater();
		sendReply(message, PortalResponse::Failed, {});
	}
	return PortalResponse::Success;
}

QDBusUnixFileDescriptor RemoteDesktopPortal::ConnectToEIS(
	const QDBusObjectPath& sessionHandle, const QString& appId,
	const QVariantMap& options, const QDBusMessage& message) {
	static_cast<void>(appId);
	static_cast<void>(options);
	PortalSession* session = sessions_.findSession(sessionHandle.path());
	if (!session || !session->isStarted() || session->pendingEisFd < 0) {
		message.setDelayedReply(true);
		QDBusConnection::sessionBus().send(message.createErrorReply(
			QStringLiteral("org.freedesktop.portal.Error.Failed"),
			QStringLiteral("No EIS connection available for session")));
		return {};
	}
	qInfo() << "RemoteDesktop handing EIS connection to client";
	QDBusUnixFileDescriptor fd{session->pendingEisFd};
	::close(session->pendingEisFd);
	session->pendingEisFd = -1;
	return fd;
}

QString RemoteDesktopPortal::outputForStream(
	const PortalSession& session, uint nodeId) const {
	for (const auto& binding : session.streams) {
		if (binding.pipewire && binding.pipewire->nodeId() == nodeId) {
			return binding.sourceTarget;
		}
	}
	return {};
}

void RemoteDesktopPortal::NotifyPointerMotion(
	const QDBusObjectPath& sessionHandle, const QVariantMap&, double dx,
	double dy) {
	if (PortalSession* s = sessions_.findSession(sessionHandle.path());
			s && !s->eisSessionId.isEmpty()) {
		sessions_.relayPointerMotion(s->eisSessionId, dx, dy);
	}
}

void RemoteDesktopPortal::NotifyPointerMotionAbsolute(
	const QDBusObjectPath& sessionHandle, const QVariantMap&, uint stream,
	double x, double y) {
	if (PortalSession* s = sessions_.findSession(sessionHandle.path());
			s && !s->eisSessionId.isEmpty()) {
		sessions_.relayPointerMotionAbsolute(
			s->eisSessionId, outputForStream(*s, stream), x, y);
	}
}

void RemoteDesktopPortal::NotifyPointerButton(
	const QDBusObjectPath& sessionHandle, const QVariantMap&, int button,
	uint state) {
	if (PortalSession* s = sessions_.findSession(sessionHandle.path());
			s && !s->eisSessionId.isEmpty()) {
		sessions_.relayPointerButton(s->eisSessionId, button, state);
	}
}

void RemoteDesktopPortal::NotifyPointerAxis(
	const QDBusObjectPath& sessionHandle, const QVariantMap&, double dx,
	double dy) {
	if (PortalSession* s = sessions_.findSession(sessionHandle.path());
			s && !s->eisSessionId.isEmpty()) {
		sessions_.relayPointerAxis(s->eisSessionId, dx, dy);
	}
}

void RemoteDesktopPortal::NotifyPointerAxisDiscrete(
	const QDBusObjectPath& sessionHandle, const QVariantMap&, uint axis,
	int steps) {
	if (PortalSession* s = sessions_.findSession(sessionHandle.path());
			s && !s->eisSessionId.isEmpty()) {
		sessions_.relayPointerAxisDiscrete(s->eisSessionId, axis, steps);
	}
}

void RemoteDesktopPortal::NotifyKeyboardKeycode(
	const QDBusObjectPath& sessionHandle, const QVariantMap&, int keycode,
	uint state) {
	if (PortalSession* s = sessions_.findSession(sessionHandle.path());
			s && !s->eisSessionId.isEmpty()) {
		sessions_.relayKeyboardKeycode(s->eisSessionId, keycode, state);
	}
}

void RemoteDesktopPortal::NotifyKeyboardKeysym(
	const QDBusObjectPath& sessionHandle, const QVariantMap&, int keysym,
	uint state) {
	if (PortalSession* s = sessions_.findSession(sessionHandle.path());
			s && !s->eisSessionId.isEmpty()) {
		sessions_.relayKeyboardKeysym(s->eisSessionId, keysym, state);
	}
}

void RemoteDesktopPortal::NotifyTouchDown(const QDBusObjectPath& sessionHandle,
	const QVariantMap&, uint stream, uint slot, double x, double y) {
	if (PortalSession* s = sessions_.findSession(sessionHandle.path());
			s && !s->eisSessionId.isEmpty()) {
		sessions_.relayTouchDown(
			s->eisSessionId, outputForStream(*s, stream), slot, x, y);
	}
}

void RemoteDesktopPortal::NotifyTouchMotion(
	const QDBusObjectPath& sessionHandle, const QVariantMap&, uint stream,
	uint slot, double x, double y) {
	if (PortalSession* s = sessions_.findSession(sessionHandle.path());
			s && !s->eisSessionId.isEmpty()) {
		sessions_.relayTouchMotion(
			s->eisSessionId, outputForStream(*s, stream), slot, x, y);
	}
}

void RemoteDesktopPortal::NotifyTouchUp(const QDBusObjectPath& sessionHandle,
	const QVariantMap&, uint slot) {
	if (PortalSession* s = sessions_.findSession(sessionHandle.path());
			s && !s->eisSessionId.isEmpty()) {
		sessions_.relayTouchUp(s->eisSessionId, slot);
	}
}

} // namespace pane::portal
