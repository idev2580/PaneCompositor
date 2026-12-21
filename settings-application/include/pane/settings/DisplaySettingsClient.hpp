// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

class QDBusInterface;

namespace pane::settings {

// QML-facing client for org.pane.Settings.Display on the session bus.
// Keeps a selected output with its info and modes, plus the info of every
// output for the layout canvas. When the daemon is missing, available is
// false and every list stays empty.
class DisplaySettingsClient : public QObject {
	Q_OBJECT
	Q_PROPERTY(QStringList outputs READ outputs NOTIFY outputsChanged)
	Q_PROPERTY(QString selectedOutput READ selectedOutput NOTIFY selectedOutputChanged)
	Q_PROPERTY(QVariantMap outputInfo READ outputInfo NOTIFY outputInfoChanged)
	Q_PROPERTY(QVariantList modes READ modes NOTIFY modesChanged)
	Q_PROPERTY(QString primary READ primary NOTIFY primaryChanged)
	Q_PROPERTY(QVariantList allInfos READ allInfos NOTIFY allInfosChanged)
	Q_PROPERTY(QVariantList touchDevices READ touchDevices NOTIFY touchDevicesChanged)
	Q_PROPERTY(bool available READ available NOTIFY availableChanged)
	// Whether X11 apps are enlarged on scaled monitors (default false).
	Q_PROPERTY(bool xwaylandScaleApps READ xwaylandScaleApps NOTIFY xwaylandScaleAppsChanged)
	// Whether newly connected HiDPI monitors automatically adopt their
	// EDID-recommended scale (default true).
	Q_PROPERTY(bool autoHiDpi READ autoHiDpi NOTIFY autoHiDpiChanged)

public:
	explicit DisplaySettingsClient(QObject* parent = nullptr);

	[[nodiscard]] QStringList outputs() const { return outputs_; }
	[[nodiscard]] QString selectedOutput() const { return selected_; }
	[[nodiscard]] QVariantMap outputInfo() const { return info_; }
	[[nodiscard]] QVariantList modes() const { return modes_; }
	[[nodiscard]] QString primary() const { return primary_; }
	[[nodiscard]] QVariantList allInfos() const { return allInfos_; }
	[[nodiscard]] QVariantList touchDevices() const { return touchDevices_; }
	[[nodiscard]] bool available() const { return available_; }
	[[nodiscard]] bool xwaylandScaleApps() const { return xwaylandScaleApps_; }
	[[nodiscard]] bool autoHiDpi() const { return autoHiDpi_; }

	Q_INVOKABLE void refresh();
	Q_INVOKABLE void selectOutput(const QString& name);
	Q_INVOKABLE bool applyConfig(const QVariantMap& config);
	Q_INVOKABLE bool applyOutput(const QString& name, const QVariantMap& config);
	Q_INVOKABLE bool setPrimary(const QString& name);
	Q_INVOKABLE bool setOutputTouch(
		const QString& name, const QStringList& touches);
	Q_INVOKABLE bool setXwaylandScaleApps(bool enabled);
	Q_INVOKABLE bool setAutoHiDpi(bool enabled);

	// Normalizes QML-side numeric types to the D-Bus wire types the
	// daemon and compositor expect (notably transform as uint32).
	[[nodiscard]] static QVariantMap toWireConfig(const QVariantMap& config);

signals:
	void outputsChanged();
	void selectedOutputChanged();
	void outputInfoChanged();
	void modesChanged();
	void primaryChanged();
	void allInfosChanged();
	void touchDevicesChanged();
	void availableChanged();
	void xwaylandScaleAppsChanged();
	void autoHiDpiChanged();

private slots:
	void onDaemonChanged();
	void onServiceOwnerChanged(const QString& name, const QString& oldOwner,
		const QString& newOwner);

private:
	bool queryDaemon();
	void setAvailable(bool available);

	QDBusInterface* iface_{nullptr};
	QStringList outputs_;
	QString selected_;
	QVariantMap info_;
	QVariantList modes_;
	QString primary_;
	QVariantList allInfos_;
	QVariantList touchDevices_;
	bool available_{false};
	bool xwaylandScaleApps_{false};
	bool autoHiDpi_{true};
};

} // namespace pane::settings
