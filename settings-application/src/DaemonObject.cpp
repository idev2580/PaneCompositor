// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/settings/DaemonObject.hpp"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QMetaMethod>
#include <QVariantMap>

namespace pane::settings {
namespace {

constexpr const char* serviceName = "org.pane.Settings";

} // namespace

DaemonObject::DaemonObject(
	const QString& name, const QStringList& signalNames, QObject* parent)
	: QObject{parent}, name_{name}, signalNames_{signalNames} {
	QDBusConnection bus = QDBusConnection::sessionBus();
	iface_ = new QDBusInterface{QString::fromLatin1(serviceName), path(),
		interfaceName(), bus, this};
	for (const QString& signal : signalNames_) {
		bus.connect(QString::fromLatin1(serviceName), path(), interfaceName(),
			signal, this, SLOT(onSignal(QDBusMessage)));
	}
	if (bus.interface()) {
		connect(bus.interface(), &QDBusConnectionInterface::serviceOwnerChanged,
			this, &DaemonObject::onServiceOwnerChanged);
		setAvailable(bus.interface()->isServiceRegistered(
			QString::fromLatin1(serviceName)));
	}
}

QString DaemonObject::path() const {
	return QStringLiteral("/org/pane/Settings/") + name_;
}

QString DaemonObject::interfaceName() const {
	return QStringLiteral("org.pane.Settings.") + name_;
}

QVariantList DaemonObject::arguments(const QString& method, const QVariantList& args) {
	// An interface made while the daemon was away has no introspection
	// data; make it again.
	if (!iface_->isValid()) {
		delete iface_;
		iface_ = new QDBusInterface{QString::fromLatin1(serviceName), path(),
			interfaceName(), QDBusConnection::sessionBus(), this};
	}
	QVariantList result = fromQmlList(args);
	// QML passes a whole number as an int, even for a double parameter
	// (a volume of 1); QtDBus sends arguments with their own type, so
	// they are converted to the parameter types of the method.
	const QMetaObject* meta = iface_->metaObject();
	for (int i = meta->methodOffset(); i < meta->methodCount(); ++i) {
		const QMetaMethod each = meta->method(i);
		if (QString::fromLatin1(each.name()) != method ||
			each.parameterCount() != result.size()) {
			continue;
		}
		for (int arg = 0; arg < result.size(); ++arg) {
			const QMetaType wanted = each.parameterMetaType(arg);
			if (wanted == QMetaType::fromType<double>() &&
				result.at(arg).metaType() != wanted) {
				result[arg] = result.at(arg).toDouble();
			}
		}
		break;
	}
	return result;
}

QVariant DaemonObject::call(const QString& method, const QVariantList& args) {
	const QDBusMessage reply =
		iface_->callWithArgumentList(QDBus::Block, method, arguments(method, args));
	if (reply.type() != QDBusMessage::ReplyMessage) {
		qWarning("pane-settings: %s.%s failed: %s", qPrintable(name_),
			qPrintable(method), qPrintable(reply.errorMessage()));
		return {};
	}
	setAvailable(true);
	return reply.arguments().isEmpty() ? QVariant{}
										: toQml(reply.arguments().constFirst());
}

void DaemonObject::callLater(
	const QString& tag, const QString& method, const QVariantList& args) {
	auto* watcher = new QDBusPendingCallWatcher{
		iface_->asyncCallWithArgumentList(method, arguments(method, args)), this};
	connect(watcher, &QDBusPendingCallWatcher::finished, this,
		[this, tag](QDBusPendingCallWatcher* finished) {
			finished->deleteLater();
			const QDBusMessage reply = finished->reply();
			if (reply.type() != QDBusMessage::ReplyMessage) {
				emit replied(tag, QVariant{}, reply.errorMessage());
				return;
			}
			emit replied(tag,
				reply.arguments().isEmpty() ? QVariant{}
											: toQml(reply.arguments().constFirst()),
				QString{});
		});
}

QVariant DaemonObject::toQml(const QVariant& value) {
	if (value.metaType() == QMetaType::fromType<QDBusVariant>()) {
		return toQml(value.value<QDBusVariant>().variant());
	}
	if (value.metaType() == QMetaType::fromType<QDBusObjectPath>()) {
		return value.value<QDBusObjectPath>().path();
	}
	if (value.metaType() == QMetaType::fromType<QVariantMap>()) {
		QVariantMap result;
		const QVariantMap map = value.toMap();
		for (auto it = map.cbegin(); it != map.cend(); ++it) {
			result.insert(it.key(), toQml(it.value()));
		}
		return result;
	}
	if (value.metaType() == QMetaType::fromType<QVariantList>()) {
		QVariantList result;
		for (const QVariant& each : value.toList()) {
			result.append(toQml(each));
		}
		return result;
	}
	if (value.metaType() != QMetaType::fromType<QDBusArgument>()) {
		return value;
	}
	const auto argument = value.value<QDBusArgument>();
	switch (argument.currentType()) {
	case QDBusArgument::MapType: {
		QVariantMap result;
		argument.beginMap();
		while (!argument.atEnd()) {
			argument.beginMapEntry();
			const QVariant key = toQml(argument.asVariant());
			const QVariant entry = toQml(argument.asVariant());
			argument.endMapEntry();
			result.insert(key.toString(), entry);
		}
		argument.endMap();
		return result;
	}
	case QDBusArgument::ArrayType: {
		QVariantList result;
		argument.beginArray();
		while (!argument.atEnd()) {
			result.append(toQml(argument.asVariant()));
		}
		argument.endArray();
		return result;
	}
	case QDBusArgument::StructureType: {
		QVariantList result;
		argument.beginStructure();
		while (!argument.atEnd()) {
			result.append(toQml(argument.asVariant()));
		}
		argument.endStructure();
		return result;
	}
	default:
		return toQml(argument.asVariant());
	}
}

QVariant DaemonObject::fromQml(const QVariant& value) {
	if (value.metaType() == QMetaType::fromType<QVariantMap>()) {
		QVariantMap result;
		const QVariantMap map = value.toMap();
		for (auto it = map.cbegin(); it != map.cend(); ++it) {
			// undefined and null cannot be sent over D-Bus.
			if (!it.value().isValid() || it.value().isNull()) {
				continue;
			}
			result.insert(it.key(), fromQml(it.value()));
		}
		return result;
	}
	if (value.metaType() == QMetaType::fromType<QVariantList>()) {
		const QVariantList list = value.toList();
		bool allText = true;
		for (const QVariant& each : list) {
			allText = allText && each.metaType() == QMetaType::fromType<QString>();
		}
		if (allText) {
			return value.toStringList();
		}
		QVariantList result;
		for (const QVariant& each : list) {
			result.append(fromQml(each));
		}
		return result;
	}
	return value;
}

QVariantList DaemonObject::fromQmlList(const QVariantList& args) {
	QVariantList result;
	for (const QVariant& each : args) {
		result.append(fromQml(each));
	}
	return result;
}

void DaemonObject::onSignal(const QDBusMessage& message) {
	QVariantList arguments;
	for (const QVariant& each : message.arguments()) {
		arguments.append(toQml(each));
	}
	emit daemonSignal(message.member(), arguments);
}

void DaemonObject::onServiceOwnerChanged(
	const QString& service, const QString& oldOwner, const QString& newOwner) {
	static_cast<void>(oldOwner);
	if (service != QString::fromLatin1(serviceName)) {
		return;
	}
	setAvailable(!newOwner.isEmpty());
	if (!newOwner.isEmpty()) {
		emit restarted();
	}
}

void DaemonObject::setAvailable(bool available) {
	if (available_ == available) {
		return;
	}
	available_ = available;
	emit availableChanged();
}

} // namespace pane::settings
