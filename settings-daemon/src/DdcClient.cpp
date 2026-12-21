// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/DdcClient.hpp"

#include "pane/daemon/BrightnessScale.hpp"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDebug>
#include <QTimer>

#include <utility>

namespace pane::daemon {
namespace {

constexpr int writeDelayMs = 150;

constexpr const char* serviceName = "com.ddcutil.DdcutilService";
constexpr const char* objectPath = "/com/ddcutil/DdcutilObject";
constexpr const char* interfaceName = "com.ddcutil.DdcutilInterface";
constexpr uchar brightnessVcp = 0x10;

QDBusMessage methodCall(const char* method) {
	return QDBusMessage::createMethodCall(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QString::fromLatin1(method));
}

// detected_displays: a(iiisssqsu) = display_number, usb_bus, usb_device,
// manufacturer_id, model_name, serial_number, product_code, edid_txt,
// binary_serial_number (ddcutil-service AttributesReturnedByDetect).
QList<DdcClient::Display> parseDisplays(const QDBusArgument& argument) {
	QList<DdcClient::Display> result;
	argument.beginArray();
	while (!argument.atEnd()) {
		int displayNumber{};
		int usbBus{};
		int usbDevice{};
		QString manufacturerId;
		QString model;
		QString serial;
		ushort productCode{};
		QString edid;
		uint binarySerial{};
		argument.beginStructure();
		argument >> displayNumber >> usbBus >> usbDevice >> manufacturerId >>
			model >> serial >> productCode >> edid >> binarySerial;
		argument.endStructure();
		result.append(DdcClient::Display{edid, manufacturerId, model, serial,
			std::nullopt, std::nullopt});
	}
	argument.endArray();
	return result;
}

} // namespace

DdcClient::DdcClient(QObject* parent) : QObject{parent}, writeTimer_{new QTimer{this}} {
	writeTimer_->setSingleShot(true);
	writeTimer_->setInterval(writeDelayMs);
	connect(writeTimer_, &QTimer::timeout, this, &DdcClient::flushWrites);
}

void DdcClient::subscribe() {
	QDBusConnection bus = QDBusConnection::sessionBus();
	bus.connect(QString::fromLatin1(serviceName), QString::fromLatin1(objectPath),
		QString::fromLatin1(interfaceName), QStringLiteral("VcpValueChanged"),
		this,
		SLOT(onVcpValueChanged(int, QString, uchar, ushort, QString, QString, uint)));
	bus.connect(QString::fromLatin1(serviceName), QString::fromLatin1(objectPath),
		QString::fromLatin1(interfaceName),
		QStringLiteral("ConnectedDisplaysChanged"), this,
		SLOT(onConnectedDisplaysChanged(QString, int, uint)));
}

void DdcClient::refresh() {
	QDBusMessage call = methodCall("Detect");
	call << 0U;
	auto* watcher = new QDBusPendingCallWatcher{
		QDBusConnection::sessionBus().asyncCall(call, 30000), this};
	connect(watcher, &QDBusPendingCallWatcher::finished, this,
		[this](QDBusPendingCallWatcher* finished) {
			finished->deleteLater();
			const QDBusMessage reply = finished->reply();
			if (reply.type() == QDBusMessage::ErrorMessage) {
				qInfo() << "Brightness: ddcutil-service unavailable:"
						<< reply.errorMessage();
				displays_.clear();
				emit displaysChanged();
				return;
			}
			const QList<QVariant> args = reply.arguments();
			if (args.size() < 4) {
				return;
			}
			if (args.at(2).toInt() != 0) {
				// e.g. I2cDevNoModule / I2cDevNoPermissions.
				qInfo() << "Brightness: ddcutil-service detect failed:"
						<< args.at(3).toString();
			}
			displays_ = parseDisplays(args.at(1).value<QDBusArgument>());
			qInfo() << "Brightness: DDC/CI displays:" << displays_.size();
			emit displaysChanged();
			for (const Display& each : displays_) {
				readBrightness(each.edid);
			}
		});
}

const DdcClient::Display* DdcClient::display(const QString& edid) const {
	for (const Display& each : displays_) {
		if (each.edid == edid) {
			return &each;
		}
	}
	return nullptr;
}

void DdcClient::readBrightness(const QString& edid) {
	QDBusMessage call = methodCall("GetVcp");
	call << -1 << edid << QVariant::fromValue(brightnessVcp) << 0U;
	auto* watcher = new QDBusPendingCallWatcher{
		QDBusConnection::sessionBus().asyncCall(call), this};
	connect(watcher, &QDBusPendingCallWatcher::finished, this,
		[this, edid](QDBusPendingCallWatcher* finished) {
			finished->deleteLater();
			const QDBusMessage reply = finished->reply();
			const QList<QVariant> args = reply.arguments();
			if (reply.type() == QDBusMessage::ErrorMessage || args.size() < 5 ||
				args.at(3).toInt() != 0) {
				qInfo() << "Brightness: GetVcp failed for a DDC display";
				return;
			}
			// The maximum is always taken (setBrightness needs it); the
			// current value only when no newer one is being written.
			const bool keepCurrent = writing(edid);
			for (Display& each : displays_) {
				if (each.edid == edid) {
					// A display re-detected during a write has no value yet:
					// it takes the one being written, or else the read one.
					if (!keepCurrent || !each.current) {
						each.current = pendingWrites_.contains(edid)
							? pendingWrites_.value(edid)
							: args.at(0).toUInt();
					}
					each.max = args.at(1).toUInt();
				}
			}
			emit brightnessChanged(edid);
		});
}

bool DdcClient::writing(const QString& edid) const {
	return pendingWrites_.contains(edid) || writesInFlight_.contains(edid);
}

void DdcClient::setBrightness(const QString& edid, double fraction) {
	Display* target = nullptr;
	for (Display& each : displays_) {
		if (each.edid == edid) {
			target = &each;
		}
	}
	if (!target || !target->max) {
		return;
	}
	// Any brightness above 0 stays above 0 on monitors with few steps
	// (the panel offers 1% at the lowest, D42).
	unsigned raw = BrightnessScale::toRaw(fraction, *target->max);
	if (fraction > 0.0 && raw == 0) {
		raw = 1;
	}
	target->current = raw;
	pendingWrites_.insert(edid, raw);
	if (!writeTimer_->isActive()) {
		writeTimer_->start();
	}
	emit brightnessChanged(edid);
}

void DdcClient::flushWrites() {
	const QHash<QString, unsigned> writes = std::exchange(pendingWrites_, {});
	for (auto it = writes.cbegin(); it != writes.cend(); ++it) {
		const QString edid = it.key();
		++writesInFlight_[edid];
		QDBusMessage call = methodCall("SetVcp");
		call << -1 << edid << QVariant::fromValue(brightnessVcp)
			 << QVariant::fromValue(static_cast<ushort>(it.value())) << 0U;
		auto* watcher = new QDBusPendingCallWatcher{
			QDBusConnection::sessionBus().asyncCall(call), this};
		connect(watcher, &QDBusPendingCallWatcher::finished, this,
			[this, edid](QDBusPendingCallWatcher* finished) {
				finished->deleteLater();
				if (--writesInFlight_[edid] <= 0) {
					writesInFlight_.remove(edid);
				}
				const QDBusMessage reply = finished->reply();
				// SetVcp returns (status, message); non-zero status is an error.
				const bool failed = reply.type() == QDBusMessage::ErrorMessage ||
					(!reply.arguments().isEmpty() && reply.arguments().first().toInt() != 0);
				if (failed) {
					qWarning() << "Brightness: SetVcp failed for a DDC display, re-reading";
					readBrightness(edid);
				}
			});
	}
}

void DdcClient::onVcpValueChanged(int, const QString& edid, uchar vcpCode,
	ushort value, const QString&, const QString&, uint) {
	if (vcpCode != brightnessVcp || writing(edid)) {
		return;
	}
	for (Display& each : displays_) {
		if (each.edid == edid) {
			each.current = value;
			emit brightnessChanged(edid);
		}
	}
}

void DdcClient::onConnectedDisplaysChanged(const QString&, int, uint) {
	refresh();
}

} // namespace pane::daemon
