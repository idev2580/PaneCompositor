// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/portal/ScreenCastPortal.hpp"

#include "pane/portal/ConsentDialogController.hpp"
#include "pane/portal/PortalRequest.hpp"
#include "pane/portal/PortalSession.hpp"
#include "pane/portal/PortalTypes.hpp"
#include "pane/portal/SessionManager.hpp"
#include "pane/portal/WaylandCaptureClient.hpp"

#include <QDBusArgument>
#include <QDBusConnection>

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

ScreenCastPortal::ScreenCastPortal(SessionManager& sessions,
	ConsentDialogController& consent, QObject* parent)
	: QDBusAbstractAdaptor{parent}, sessions_{sessions}, consent_{consent} {}

QString ScreenCastPortal::extractRestoreToken(const QVariantMap& options) {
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

uint ScreenCastPortal::CreateSession(const QDBusObjectPath& handle,
	const QDBusObjectPath& sessionHandle, const QString& appId,
	const QVariantMap& options, QVariantMap& results) {
	static_cast<void>(handle);
	static_cast<void>(options);
	PortalSession* session =
		sessions_.createSession(sessionHandle, appId, false);
	if (!session) {
		return PortalResponse::Failed;
	}
	results.insert(QStringLiteral("session_id"), session->id());
	return PortalResponse::Success;
}

uint ScreenCastPortal::SelectSources(const QDBusObjectPath& handle,
	const QDBusObjectPath& sessionHandle, const QString& appId,
	const QVariantMap& options, QVariantMap& results) {
	static_cast<void>(handle);
	static_cast<void>(appId);
	static_cast<void>(results);
	PortalSession* session = sessions_.findSession(sessionHandle.path());
	if (!session) {
		return PortalResponse::Failed;
	}
	session->screenCastSelected = true;
	session->requestedSourceTypes =
		options.value(QStringLiteral("types"), ScreenCastSourceType::Monitor)
			.toUInt();
	session->allowMultipleSources =
		options.value(QStringLiteral("multiple"), false).toBool();
	session->requestedCursorMode =
		options
			.value(QStringLiteral("cursor_mode"), ScreenCastCursorMode::Hidden)
			.toUInt();
	session->screenCastPersistMode =
		options.value(QStringLiteral("persist_mode"), 0U).toUInt();
	session->screenCastRestoreToken = extractRestoreToken(options);
	return PortalResponse::Success;
}

uint ScreenCastPortal::Start(const QDBusObjectPath& handle,
	const QDBusObjectPath& sessionHandle, const QString& appId,
	const QString& parentWindow, const QVariantMap& options,
	const QDBusMessage& message, QVariantMap& results) {
	static_cast<void>(parentWindow);
	static_cast<void>(options);
	static_cast<void>(results);
	message.setDelayedReply(true);

	PortalSession* session = sessions_.findSession(sessionHandle.path());
	if (!session) {
		sendReply(message, PortalResponse::Failed, {});
		return PortalResponse::Failed;
	}

	auto finishWithSelection =
		[this, message, sessionPath = sessionHandle.path(), appId](
			const QString& kind, const QString& target, const QString& label,
			bool remember) {
			PortalSession* live = sessions_.findSession(sessionPath);
			if (!live) {
				sendReply(message, PortalResponse::Failed, {});
				return;
			}
			if (!sessions_.startCaptureForSession(*live, kind, target, label)) {
				sendReply(message, PortalResponse::Failed, {});
				return;
			}
			sessions_.notifySessionStarted(*live);
			QVariantMap out;
			out.insert(QStringLiteral("streams"),
				QVariant::fromValue(live->streamInfoList()));
			const std::uint32_t effectivePersist =
				remember ? live->screenCastPersistMode : 0U;
			out.insert(QStringLiteral("persist_mode"), effectivePersist);
			if (effectivePersist != 0U) {
				RestoreTokenEntry entry;
				entry.appId = appId;
				entry.persistMode = effectivePersist;
				entry.hasScreenCast = true;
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

	// Fast path: restore_token matched a previously authorized source.
	if (const auto restored = sessions_.tokenStore().lookup(
			session->screenCastRestoreToken, appId);
			restored && restored->hasScreenCast) {
		finishWithSelection(restored->sourceKind, restored->sourceTarget,
			restored->sourceTarget, session->screenCastPersistMode != 0U);
		return PortalResponse::Success;
	}

	auto* request = new PortalRequest{
		handle, [this]() { consent_.cancel(); }, this};
	ConsentPrompt prompt;
	prompt.mode = QStringLiteral("screencast");
	prompt.appId = appId;
	prompt.askScreenCast = true;
	prompt.allowMonitors =
		(session->requestedSourceTypes & ScreenCastSourceType::Monitor) != 0U;
	prompt.allowWindows =
		(session->requestedSourceTypes & ScreenCastSourceType::Window) != 0U;
	prompt.allowPersist = session->screenCastPersistMode != 0U;
	prompt.monitors = monitorChoices(sessions_.captureClient());
	prompt.windows = windowChoices(sessions_.captureClient());

	if (!consent_.startPrompt(prompt,
			[message, request, finishWithSelection](const ConsentResult& res) {
				request->deleteLater();
				if (!res.accepted) {
					sendReply(message, PortalResponse::Cancelled, {});
					return;
				}
				finishWithSelection(res.sourceKind, res.sourceTarget,
					res.sourceLabel, res.rememberPermission);
			})) {
		request->deleteLater();
		sendReply(message, PortalResponse::Failed, {});
	}
	return PortalResponse::Success;
}

} // namespace pane::portal
