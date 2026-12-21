// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/portal/SessionManager.hpp"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDBusUnixFileDescriptor>
#include <QDebug>

#include <unistd.h>

namespace pane::portal {
namespace {

constexpr const char* compositorService = "org.pane.Compositor";
constexpr const char* remoteInputPath = "/org/pane/Compositor/RemoteInput";
constexpr const char* remoteInputInterface = "org.pane.Compositor.RemoteInput";

} // namespace

SessionManager::SessionManager(QString tokenFilePath, QObject* parent)
	: QObject{parent}, capture_{this}, tokens_{std::move(tokenFilePath)} {
	tokens_.load();
}

SessionManager::~SessionManager() {
	stopAllSessions();
}

bool SessionManager::initializeRuntime() {
	const bool wlOk = capture_.connectToCompositor();
	const bool pwOk = pipewire_.initialize();
	return wlOk || pwOk;
}

PortalSession* SessionManager::createSession(const QDBusObjectPath& handle,
	const QString& appId, bool isRemoteDesktop) {
	if (handle.path().isEmpty() || sessions_.contains(handle.path())) {
		return nullptr;
	}
	auto* session =
		new PortalSession{*this, handle, appId, isRemoteDesktop, this};
	sessions_.insert(handle.path(), session);
	return session;
}

PortalSession* SessionManager::findSession(const QString& path) const {
	return sessions_.value(path, nullptr);
}

void SessionManager::removeSession(const QString& path) {
	if (PortalSession* session = sessions_.take(path)) {
		const bool wasActive = session->isStarted();
		session->deleteLater();
		if (wasActive) {
			Q_EMIT activeSessionsChanged();
		}
	}
}

bool SessionManager::startCaptureForSession(PortalSession& session,
	const QString& sourceKind, const QString& target, const QString& label) {
	if (!pipewire_.available() || !capture_.connected()) {
		return false;
	}
	std::uint32_t initW = 1920U;
	std::uint32_t initH = 1080U;
	if (sourceKind != QStringLiteral("window")) {
		for (const OutputDescriptor& out : capture_.outputs()) {
			if (target.isEmpty() || out.name == target) {
				if (out.width > 0 && out.height > 0) {
					initW = static_cast<std::uint32_t>(out.width);
					initH = static_cast<std::uint32_t>(out.height);
				}
				break;
			}
		}
	}
	auto pwStream = PipeWireStream::create(pipewire_,
		QStringLiteral("pane-cast-%1").arg(target.isEmpty() ? sourceKind : target)
			.toStdString(),
		initW, initH, true);
	if (!pwStream) {
		return false;
	}
	PipeWireStream* rawPw = pwStream.get();
	const bool paintCursors =
		(session.requestedCursorMode & ScreenCastCursorMode::Embedded) != 0U;
	const QString sessionPath = session.id();
	const std::uint64_t captureId = capture_.startStream(
		sourceKind, target, paintCursors,
		[rawPw](const std::uint8_t* pixels, std::uint32_t width,
			std::uint32_t height, std::uint32_t stride, bool hasAlpha) {
			rawPw->pushFrame(pixels, width, height, stride, hasAlpha);
		},
		[this, sessionPath]() {
			if (PortalSession* active = findSession(sessionPath)) {
				active->closeFromHost();
			}
		});
	if (captureId == 0U) {
		return false;
	}
	PortalSession::StreamBinding binding;
	binding.sourceKind = sourceKind;
	binding.sourceTarget = target;
	binding.sourceLabel = label;
	binding.captureId = captureId;
	binding.pipewire = std::move(pwStream);
	session.streams.push_back(std::move(binding));
	return true;
}

bool SessionManager::openCompositorEisSession(
	PortalSession& session, std::uint32_t devices) {
	if (devices == 0U) {
		return true;
	}
	QDBusMessage call = QDBusMessage::createMethodCall(
		QString::fromLatin1(compositorService),
		QString::fromLatin1(remoteInputPath),
		QString::fromLatin1(remoteInputInterface),
		QStringLiteral("OpenEisSession"));
	call << devices;
	const QDBusMessage reply = QDBusConnection::sessionBus().call(call);
	if (reply.type() != QDBusMessage::ReplyMessage ||
			reply.arguments().size() < 2) {
		qWarning() << "OpenEisSession failed:" << reply.errorMessage();
		return false;
	}
	const QString eisId = reply.arguments().at(0).toString();
	const auto fdArg =
		reply.arguments().at(1).value<QDBusUnixFileDescriptor>();
	if (eisId.isEmpty() || !fdArg.isValid()) {
		return false;
	}
	const int dupFd = ::dup(fdArg.fileDescriptor());
	if (dupFd < 0) {
		return false;
	}
	session.eisSessionId = eisId;
	session.pendingEisFd = dupFd;
	session.grantedDevices = devices;
	return true;
}

void SessionManager::closeCompositorEisSession(const QString& eisSessionId) {
	if (eisSessionId.isEmpty()) {
		return;
	}
	QDBusMessage call = QDBusMessage::createMethodCall(
		QString::fromLatin1(compositorService),
		QString::fromLatin1(remoteInputPath),
		QString::fromLatin1(remoteInputInterface),
		QStringLiteral("CloseEisSession"));
	call << eisSessionId;
	QDBusConnection::sessionBus().asyncCall(call);
}

void SessionManager::notifySessionStarted(PortalSession& session) {
	session.markStarted();
	Q_EMIT activeSessionsChanged();
}

void SessionManager::relayPointerMotion(
	const QString& eisId, double dx, double dy) {
	QDBusMessage call = QDBusMessage::createMethodCall(
		QString::fromLatin1(compositorService),
		QString::fromLatin1(remoteInputPath),
		QString::fromLatin1(remoteInputInterface),
		QStringLiteral("NotifyPointerMotion"));
	call << eisId << dx << dy;
	QDBusConnection::sessionBus().asyncCall(call);
}

void SessionManager::relayPointerMotionAbsolute(
	const QString& eisId, const QString& output, double x, double y) {
	QDBusMessage call = QDBusMessage::createMethodCall(
		QString::fromLatin1(compositorService),
		QString::fromLatin1(remoteInputPath),
		QString::fromLatin1(remoteInputInterface),
		QStringLiteral("NotifyPointerMotionAbsolute"));
	call << eisId << output << x << y;
	QDBusConnection::sessionBus().asyncCall(call);
}

void SessionManager::relayPointerButton(
	const QString& eisId, std::int32_t button, std::uint32_t state) {
	QDBusMessage call = QDBusMessage::createMethodCall(
		QString::fromLatin1(compositorService),
		QString::fromLatin1(remoteInputPath),
		QString::fromLatin1(remoteInputInterface),
		QStringLiteral("NotifyPointerButton"));
	call << eisId << button << state;
	QDBusConnection::sessionBus().asyncCall(call);
}

void SessionManager::relayPointerAxis(
	const QString& eisId, double dx, double dy) {
	QDBusMessage call = QDBusMessage::createMethodCall(
		QString::fromLatin1(compositorService),
		QString::fromLatin1(remoteInputPath),
		QString::fromLatin1(remoteInputInterface),
		QStringLiteral("NotifyPointerAxis"));
	call << eisId << dx << dy;
	QDBusConnection::sessionBus().asyncCall(call);
}

void SessionManager::relayPointerAxisDiscrete(
	const QString& eisId, std::uint32_t axis, std::int32_t steps) {
	QDBusMessage call = QDBusMessage::createMethodCall(
		QString::fromLatin1(compositorService),
		QString::fromLatin1(remoteInputPath),
		QString::fromLatin1(remoteInputInterface),
		QStringLiteral("NotifyPointerAxisDiscrete"));
	call << eisId << axis << steps;
	QDBusConnection::sessionBus().asyncCall(call);
}

void SessionManager::relayKeyboardKeycode(
	const QString& eisId, std::int32_t keycode, std::uint32_t state) {
	QDBusMessage call = QDBusMessage::createMethodCall(
		QString::fromLatin1(compositorService),
		QString::fromLatin1(remoteInputPath),
		QString::fromLatin1(remoteInputInterface),
		QStringLiteral("NotifyKeyboardKeycode"));
	call << eisId << keycode << state;
	QDBusConnection::sessionBus().asyncCall(call);
}

void SessionManager::relayKeyboardKeysym(
	const QString& eisId, std::int32_t keysym, std::uint32_t state) {
	QDBusMessage call = QDBusMessage::createMethodCall(
		QString::fromLatin1(compositorService),
		QString::fromLatin1(remoteInputPath),
		QString::fromLatin1(remoteInputInterface),
		QStringLiteral("NotifyKeyboardKeysym"));
	call << eisId << keysym << state;
	QDBusConnection::sessionBus().asyncCall(call);
}

void SessionManager::relayTouchDown(const QString& eisId, const QString& output,
	std::uint32_t slot, double x, double y) {
	QDBusMessage call = QDBusMessage::createMethodCall(
		QString::fromLatin1(compositorService),
		QString::fromLatin1(remoteInputPath),
		QString::fromLatin1(remoteInputInterface),
		QStringLiteral("NotifyTouchDown"));
	call << eisId << output << slot << x << y;
	QDBusConnection::sessionBus().asyncCall(call);
}

void SessionManager::relayTouchMotion(const QString& eisId,
	const QString& output, std::uint32_t slot, double x, double y) {
	QDBusMessage call = QDBusMessage::createMethodCall(
		QString::fromLatin1(compositorService),
		QString::fromLatin1(remoteInputPath),
		QString::fromLatin1(remoteInputInterface),
		QStringLiteral("NotifyTouchMotion"));
	call << eisId << output << slot << x << y;
	QDBusConnection::sessionBus().asyncCall(call);
}

void SessionManager::relayTouchUp(const QString& eisId, std::uint32_t slot) {
	QDBusMessage call = QDBusMessage::createMethodCall(
		QString::fromLatin1(compositorService),
		QString::fromLatin1(remoteInputPath),
		QString::fromLatin1(remoteInputInterface),
		QStringLiteral("NotifyTouchUp"));
	call << eisId << slot;
	QDBusConnection::sessionBus().asyncCall(call);
}

VariantMapList SessionManager::activeSessionSummaries() const {
	VariantMapList list;
	for (const PortalSession* session : sessions_) {
		if (session && session->isStarted() && !session->isClosed()) {
			list.append(session->summary());
		}
	}
	return list;
}

bool SessionManager::stopSession(const QString& id) {
	PortalSession* session = sessions_.value(id, nullptr);
	if (!session) {
		return false;
	}
	session->closeFromHost();
	return true;
}

bool SessionManager::stopAllSessions() {
	const QStringList ids = sessions_.keys();
	bool stoppedAny = false;
	for (const QString& id : ids) {
		if (PortalSession* session = sessions_.value(id, nullptr)) {
			session->closeFromHost();
			stoppedAny = true;
		}
	}
	return stoppedAny;
}

} // namespace pane::portal
