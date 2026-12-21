// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/portal/PortalTypes.hpp"

#include <QDBusMetaType>

namespace pane::portal {

QDBusArgument& operator<<(QDBusArgument& arg, const PortalAccentColor& color) {
	arg.beginStructure();
	arg << color.r << color.g << color.b;
	arg.endStructure();
	return arg;
}

const QDBusArgument& operator>>(
	const QDBusArgument& arg, PortalAccentColor& color) {
	arg.beginStructure();
	arg >> color.r >> color.g >> color.b;
	arg.endStructure();
	return arg;
}

QDBusArgument& operator<<(QDBusArgument& arg, const PortalIntPair& pair) {
	arg.beginStructure();
	arg << pair.first << pair.second;
	arg.endStructure();
	return arg;
}

const QDBusArgument& operator>>(
	const QDBusArgument& arg, PortalIntPair& pair) {
	arg.beginStructure();
	arg >> pair.first >> pair.second;
	arg.endStructure();
	return arg;
}

QDBusArgument& operator<<(
	QDBusArgument& arg, const PortalRestoreData& restore) {
	arg.beginStructure();
	arg << restore.vendor << restore.version << restore.data;
	arg.endStructure();
	return arg;
}

const QDBusArgument& operator>>(
	const QDBusArgument& arg, PortalRestoreData& restore) {
	arg.beginStructure();
	arg >> restore.vendor >> restore.version >> restore.data;
	arg.endStructure();
	return arg;
}

QDBusArgument& operator<<(
	QDBusArgument& arg, const ScreenCastStreamInfo& stream) {
	arg.beginStructure();
	arg << stream.nodeId << stream.properties;
	arg.endStructure();
	return arg;
}

const QDBusArgument& operator>>(
	const QDBusArgument& arg, ScreenCastStreamInfo& stream) {
	arg.beginStructure();
	arg >> stream.nodeId >> stream.properties;
	arg.endStructure();
	return arg;
}

void registerPortalMetaTypes() {
	qDBusRegisterMetaType<PortalAccentColor>();
	qDBusRegisterMetaType<PortalIntPair>();
	qDBusRegisterMetaType<PortalRestoreData>();
	qDBusRegisterMetaType<PortalSettingsMap>();
	qDBusRegisterMetaType<ScreenCastStreamInfo>();
	qDBusRegisterMetaType<ScreenCastStreamList>();
	qDBusRegisterMetaType<VariantMapList>();
}

} // namespace pane::portal
