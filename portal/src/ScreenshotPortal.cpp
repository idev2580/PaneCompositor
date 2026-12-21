// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/portal/ScreenshotPortal.hpp"

#include "pane/portal/ConsentDialogController.hpp"
#include "pane/portal/PortalRequest.hpp"
#include "pane/portal/PortalTypes.hpp"
#include "pane/portal/SessionManager.hpp"
#include "pane/portal/WaylandCaptureClient.hpp"

#include <QDBusConnection>
#include <QDBusReply>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QImage>
#include <QStandardPaths>
#include <QUrl>

namespace pane::portal {
namespace {

void sendPortalReply(
	const QDBusMessage& message, std::uint32_t response, const QVariantMap& res) {
	QDBusConnection::sessionBus().send(
		message.createReply(QVariantList{response, res}));
}

QVariantList buildMonitorChoices(const WaylandCaptureClient& capture) {
	QVariantList monitors;
	for (const OutputDescriptor& out : capture.outputs()) {
		QVariantMap item;
		item.insert(QStringLiteral("id"), out.name);
		item.insert(QStringLiteral("label"),
			QStringLiteral("%1 (%2x%3)")
				.arg(out.name.isEmpty() ? QStringLiteral("Display") : out.name)
				.arg(out.width)
				.arg(out.height));
		monitors.append(item);
	}
	return monitors;
}

QVariantList buildWindowChoices(const WaylandCaptureClient& capture,
	const QString& activeWindow) {
	QVariantList windows;
	for (const ToplevelDescriptor& top : capture.toplevels()) {
		if (!activeWindow.isEmpty() && top.identifier != activeWindow) continue;
		QVariantMap item;
		item.insert(QStringLiteral("id"), top.identifier);
		item.insert(QStringLiteral("appId"), top.appId);
		const QString label = top.title.isEmpty()
			? (top.appId.isEmpty() ? top.identifier : top.appId)
			: top.title;
		item.insert(QStringLiteral("label"), label);
		windows.append(item);
	}
	return windows;
}

} // namespace

ScreenshotPortal::ScreenshotPortal(SessionManager& sessions,
	ConsentDialogController& consent, QObject* parent)
	: QDBusAbstractAdaptor{parent}, sessions_{sessions}, consent_{consent} {}

QString ScreenshotPortal::saveScreenshotImage(const QImage& image) {
	if (image.isNull()) {
		return {};
	}
	QString dir =
		QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
	if (dir.isEmpty()) {
		dir = QDir::homePath();
	}
	const QDir targetDir{QDir{dir}.filePath(QStringLiteral("Screenshots"))};
	QDir{}.mkpath(targetDir.absolutePath());
	const QString stamp = QDateTime::currentDateTime().toString(
		QStringLiteral("yyyyMMdd_HHmmss"));
	QString path = targetDir.filePath(
		QStringLiteral("Screenshot_%1.png").arg(stamp));
	int suffix = 1;
	while (QFile::exists(path)) {
		path = targetDir.filePath(
			QStringLiteral("Screenshot_%1_%2.png").arg(stamp).arg(suffix++));
	}
	return image.save(path, "PNG") ? path : QString{};
}

void ScreenshotPortal::captureAndReply(const QDBusMessage& message,
	const QString& sourceKind, const QString& target) {
	qInfo() << "Screenshot capture requested:" << sourceKind;
	if (sessions_.captureClient().connected()) {
		const bool started = sessions_.captureClient().captureOnce(
			sourceKind, target, false, [message](const QImage& image) {
				const QString saved = saveScreenshotImage(image);
				if (saved.isEmpty()) {
					qWarning() << "Screenshot capture or PNG save failed";
					sendPortalReply(message, PortalResponse::Failed, {});
					return;
				}
				qInfo() << "Screenshot PNG saved:" << image.size();
				QVariantMap res;
				res.insert(
					QStringLiteral("uri"), QUrl::fromLocalFile(saved).toString());
				sendPortalReply(message, PortalResponse::Success, res);
			});
		if (started) {
			return;
		}
	}
	// Never substitute a whole display for a selected window.
	if (sourceKind == QStringLiteral("window") || !target.isEmpty()) {
		qWarning() << "Selected screenshot source unavailable";
		sendPortalReply(message, PortalResponse::Failed, {});
		return;
	}
	// Fallback to compositor's built-in TakeFullScreen D-Bus method.
	QDBusMessage call = QDBusMessage::createMethodCall(
		QStringLiteral("org.pane.Compositor"),
		QStringLiteral("/org/pane/Compositor/Screenshot"),
		QStringLiteral("org.pane.Compositor.Screenshot"),
		QStringLiteral("TakeFullScreen"));
	const QDBusReply<QString> reply = QDBusConnection::sessionBus().call(call);
	if (!reply.isValid() || reply.value().isEmpty()) {
		sendPortalReply(message, PortalResponse::Failed, {});
		return;
	}
	QVariantMap res;
	res.insert(
		QStringLiteral("uri"), QUrl::fromLocalFile(reply.value()).toString());
	sendPortalReply(message, PortalResponse::Success, res);
}

uint ScreenshotPortal::Screenshot(const QDBusObjectPath& handle,
	const QString& appId, const QString& parentWindow,
	const QVariantMap& options, const QDBusMessage& message,
	QVariantMap& results) {
	static_cast<void>(parentWindow);
	static_cast<void>(results);
	message.setDelayedReply(true);

	const bool interactive =
		options.value(QStringLiteral("interactive"), false).toBool();
	const std::uint32_t targetMode =
		options.value(QStringLiteral("target"), 0U).toUInt();

	QString activeWindow;
	if (targetMode == 8U) {
		// Active window: query compositor's stacked window list for top active.
		QDBusMessage winCall = QDBusMessage::createMethodCall(
			QStringLiteral("org.pane.Compositor"),
			QStringLiteral("/org/pane/Compositor/Windows"),
			QStringLiteral("org.pane.Compositor.Windows"),
			QStringLiteral("ListWindows"));
		const QDBusMessage winReply =
			QDBusConnection::sessionBus().call(winCall);
		if (winReply.type() == QDBusMessage::ReplyMessage &&
				!winReply.arguments().isEmpty()) {
			const auto arg =
				winReply.arguments().at(0).value<QDBusArgument>();
			VariantMapList wins;
			arg >> wins;
			for (const QVariantMap& w : wins) {
				if (w.value(QStringLiteral("active")).toBool()) {
					const QString ident =
						w.value(QStringLiteral("identifier")).toString();
					activeWindow = ident;
					break;
				}
			}
		}
		if (activeWindow.isEmpty()) {
			qWarning() << "Active window unavailable for screenshot";
			sendPortalReply(message, PortalResponse::Failed, {});
			return PortalResponse::Failed;
		}
	}
	if (!interactive && targetMode != 2U) {
		captureAndReply(message, activeWindow.isEmpty()
			? QStringLiteral("monitor") : QStringLiteral("window"), activeWindow);
		return PortalResponse::Success;
	}

	auto* request = new PortalRequest{
		handle, [this]() { consent_.cancel(); }, this};
	ConsentPrompt prompt;
	prompt.mode = QStringLiteral("screenshot");
	prompt.appId = appId;
	prompt.askScreenCast = true;
	prompt.allowMonitors = (targetMode == 0U || targetMode == 1U);
	prompt.allowWindows = (targetMode == 0U || targetMode == 2U || targetMode == 8U);
	prompt.monitors = buildMonitorChoices(sessions_.captureClient());
	prompt.windows = buildWindowChoices(sessions_.captureClient(), activeWindow);
	if (!consent_.startPrompt(prompt,
			[this, message, request](const ConsentResult& res) {
				request->deleteLater();
				if (!res.accepted) {
					sendPortalReply(message, PortalResponse::Cancelled, {});
					return;
				}
				captureAndReply(message, res.sourceKind, res.sourceTarget);
			})) {
		request->deleteLater();
		sendPortalReply(message, PortalResponse::Failed, {});
	}
	return PortalResponse::Success;
}

uint ScreenshotPortal::PickColor(const QDBusObjectPath& handle,
	const QString& appId, const QString& parentWindow,
	const QVariantMap& options, const QDBusMessage& message,
	QVariantMap& results) {
	static_cast<void>(handle);
	static_cast<void>(appId);
	static_cast<void>(parentWindow);
	static_cast<void>(options);
	static_cast<void>(results);
	message.setDelayedReply(true);
	if (!sessions_.captureClient().connected()) {
		sendPortalReply(message, PortalResponse::Failed, {});
		return PortalResponse::Failed;
	}
	sessions_.captureClient().captureOnce(
		QStringLiteral("monitor"), QString{}, false,
		[message](const QImage& image) {
			if (image.isNull()) {
				sendPortalReply(message, PortalResponse::Failed, {});
				return;
			}
			const QColor c = image.pixelColor(image.width() / 2, image.height() / 2);
			QVariantMap res;
			res.insert(QStringLiteral("color"),
				QVariant::fromValue(PortalAccentColor{
					c.redF(), c.greenF(), c.blueF()}));
			sendPortalReply(message, PortalResponse::Success, res);
		});
	return PortalResponse::Success;
}

} // namespace pane::portal
