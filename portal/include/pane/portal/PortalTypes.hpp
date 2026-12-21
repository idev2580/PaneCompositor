// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QDBusArgument>
#include <QDBusVariant>
#include <QList>
#include <QMap>
#include <QMetaType>
#include <QString>
#include <QVariantMap>

#include <cstdint>

namespace pane::portal {

// sRGB triple (ddd) for org.freedesktop.appearance accent-color.
struct PortalAccentColor {
	double r{};
	double g{};
	double b{};

	bool operator==(const PortalAccentColor&) const = default;
};

using PortalSettingsMap = QMap<QString, QVariantMap>;

// Two-integer tuple (ii) for ScreenCast stream position and size.
struct PortalIntPair {
	std::int32_t first{};
	std::int32_t second{};

	bool operator==(const PortalIntPair&) const = default;
};

// Backend restore_data tuple (suv): vendor ("Pane"), version (1), private token.
struct PortalRestoreData {
	QString vendor;
	std::uint32_t version{};
	QDBusVariant data;
};

// One PipeWire stream entry (ua{sv}) returned by ScreenCast/RemoteDesktop Start.
struct ScreenCastStreamInfo {
	std::uint32_t nodeId{};
	QVariantMap properties;
};

using ScreenCastStreamList = QList<ScreenCastStreamInfo>;
using VariantMapList = QList<QVariantMap>;

// Portal response codes (org.freedesktop.impl.portal.*).
namespace PortalResponse {
inline constexpr std::uint32_t Success = 0U;
inline constexpr std::uint32_t Cancelled = 1U;
inline constexpr std::uint32_t Failed = 2U;
} // namespace PortalResponse

// ScreenCast source types bitmask.
namespace ScreenCastSourceType {
inline constexpr std::uint32_t Monitor = 1U << 0;
inline constexpr std::uint32_t Window = 1U << 1;
inline constexpr std::uint32_t Virtual = 1U << 2;
} // namespace ScreenCastSourceType

// ScreenCast cursor modes bitmask.
namespace ScreenCastCursorMode {
inline constexpr std::uint32_t Hidden = 1U << 0;
inline constexpr std::uint32_t Embedded = 1U << 1;
inline constexpr std::uint32_t Metadata = 1U << 2;
} // namespace ScreenCastCursorMode

// RemoteDesktop device types bitmask.
namespace RemoteDeviceMask {
inline constexpr std::uint32_t Keyboard = 1U << 0;
inline constexpr std::uint32_t Pointer = 1U << 1;
inline constexpr std::uint32_t Touch = 1U << 2;
inline constexpr std::uint32_t All = Keyboard | Pointer | Touch;
} // namespace RemoteDeviceMask

QDBusArgument& operator<<(QDBusArgument& arg, const PortalAccentColor& color);
const QDBusArgument& operator>>(
	const QDBusArgument& arg, PortalAccentColor& color);

QDBusArgument& operator<<(QDBusArgument& arg, const PortalIntPair& pair);
const QDBusArgument& operator>>(
	const QDBusArgument& arg, PortalIntPair& pair);

QDBusArgument& operator<<(
	QDBusArgument& arg, const PortalRestoreData& restore);
const QDBusArgument& operator>>(
	const QDBusArgument& arg, PortalRestoreData& restore);

QDBusArgument& operator<<(
	QDBusArgument& arg, const ScreenCastStreamInfo& stream);
const QDBusArgument& operator>>(
	const QDBusArgument& arg, ScreenCastStreamInfo& stream);

void registerPortalMetaTypes();

} // namespace pane::portal

Q_DECLARE_METATYPE(pane::portal::PortalAccentColor)
Q_DECLARE_METATYPE(pane::portal::PortalIntPair)
Q_DECLARE_METATYPE(pane::portal::PortalRestoreData)
Q_DECLARE_METATYPE(pane::portal::PortalSettingsMap)
Q_DECLARE_METATYPE(pane::portal::ScreenCastStreamInfo)
Q_DECLARE_METATYPE(pane::portal::ScreenCastStreamList)
Q_DECLARE_METATYPE(pane::portal::VariantMapList)
