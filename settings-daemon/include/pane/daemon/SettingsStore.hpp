// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

#include <optional>

namespace pane::daemon {

// Persistent display settings backed by a JSON file, keyed by monitor ID
// (see MonitorId). Layout positions (x/y) are live-only and never stored:
// every other key is restored for any combination of connected monitors.
// File layout: {"version": 2, "primary": "<monitor id or legacy name>",
//   "monitors": {"<id>": {...}}, "outputs": {"<legacy name>": {...}},
//   "inputs": {"tap_to_click": true},
//   "shell": {"bar_position": "top", "bar_monitors": "primary",
//     "color_scheme": "dark", "main_color": "purple"},
//   "lock": {"lock_after_screen_off": true, "lock_delay": 0},
//   "xwayland": {"scale_apps": false},
//   "brightness": {"<monitor id>": 0.0-1.0},
//   "shortcuts": {"<action id>": ["<key>", ...]},
//   "power": {"power_button": "system", "lid_close": "system",
//     "screen_off_timeout": 0}}.
// "outputs" only holds unmigrated version-1 entries; each entry moves to
// "monitors" (minus x/y) the next time its connector is connected.
// "inputs" holds global (not per-device) input policy.
// "shell" holds global shell chrome policy consumed by pane-shell.
// "xwayland" holds global X11 app policy ("scale_apps": enlarge X11 apps
// on scaled monitors; absent = false).
// "power" holds the power button and lid actions (docs/design/Power.md).
// "brightness" holds per-monitor brightness. It is a separate section,
// not a "monitors" key, because "monitors" entries are forwarded to the
// compositor's ApplyOutput, which rejects unknown keys
// (docs/design/ControlPanel.md D5).
// "shortcuts" holds only the shortcut actions whose keys differ from the
// compositor's defaults; an empty list means "no keys"
// (docs/design/Shortcuts.md).
class SettingsStore : public QObject {
	Q_OBJECT

public:
	[[nodiscard]] static QString defaultFilePath();

	explicit SettingsStore(const QString& filePath, QObject* parent = nullptr);

	// Loads the file. A missing file is a fresh state, not an error.
	bool load();
	bool save() const;

	[[nodiscard]] QString primary() const { return primary_; }
	void setPrimary(const QString& primary);

	[[nodiscard]] QVariantMap monitorConfig(const QString& id) const;
	// Merges patch into the monitor entry. Layout keys (x/y) are dropped:
	// positions apply live but are not persisted.
	void updateMonitorConfig(const QString& id, const QVariantMap& patch);
	// Drops one key from the monitor entry (absent key = default).
	void clearMonitorKey(const QString& id, const QString& key);
	[[nodiscard]] QStringList configuredMonitors() const;
	[[nodiscard]] QStringList autoRotateMonitors() const;

	// Version-1 entries still waiting for their connector to appear.
	[[nodiscard]] QVariantMap legacyOutputConfig(const QString& name) const;
	void dropLegacyOutput(const QString& name);
	[[nodiscard]] bool hasLegacyOutputs() const {
		return !legacyOutputs_.isEmpty();
	}

	[[nodiscard]] QVariantMap inputConfig() const { return inputs_; }
	void updateInputConfig(const QVariantMap& patch);

	[[nodiscard]] QVariantMap shellConfig() const { return shell_; }
	void updateShellConfig(const QVariantMap& patch);

	[[nodiscard]] QVariantMap xwaylandConfig() const { return xwayland_; }
	void updateXwaylandConfig(const QVariantMap& patch);
	[[nodiscard]] QVariantMap hidpiConfig() const { return hidpi_; }
	void updateHiDpiConfig(const QVariantMap& patch);
	[[nodiscard]] QVariantMap powerConfig() const { return power_; }
	void updatePowerConfig(const QVariantMap& patch);
	// Lock screen policy (docs/design/LockScreen.md). The PIN is not
	// here: it has its own file (pane-lockscreen's PinHash).
	[[nodiscard]] QVariantMap lockConfig() const { return lock_; }
	void updateLockConfig(const QVariantMap& patch);

	// Stored brightness (0.0-1.0) for a monitor ID; nullopt when unset.
	[[nodiscard]] std::optional<double> brightness(const QString& id) const;
	void setBrightness(const QString& id, double value);

	[[nodiscard]] QMap<QString, QStringList> shortcutOverrides() const {
		return shortcuts_;
	}
	void setShortcutOverrides(const QMap<QString, QStringList>& overrides);

private:
	QString filePath_;
	QString primary_;
	QMap<QString, QVariantMap> monitors_;
	QMap<QString, QVariantMap> legacyOutputs_;
	QVariantMap inputs_;
	QVariantMap shell_;
	QVariantMap xwayland_;
	QVariantMap hidpi_;
	QVariantMap power_;
	QVariantMap lock_;
	QMap<QString, double> brightness_;
	QMap<QString, QStringList> shortcuts_;
};

} // namespace pane::daemon
