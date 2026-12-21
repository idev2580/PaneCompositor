// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QObject>
#include <QString>

namespace pane::portal {

// Subscribes to org.pane.Settings.Shell for dark/light color scheme and main
// accent color. Drives both the consent UI theme and SettingsPortal.
class ColorSchemeClient final : public QObject {
	Q_OBJECT
	Q_PROPERTY(QString colorScheme READ colorScheme NOTIFY colorSchemeChanged)
	Q_PROPERTY(QString mainColor READ mainColor NOTIFY mainColorChanged)

public:
	explicit ColorSchemeClient(QObject* parent = nullptr);

	[[nodiscard]] QString colorScheme() const { return colorScheme_; }
	[[nodiscard]] QString mainColor() const { return mainColor_; }
	void setValuesForTest(const QString& scheme, const QString& color);

	Q_INVOKABLE void refresh();

Q_SIGNALS:
	void colorSchemeChanged();
	void mainColorChanged();

private Q_SLOTS:
	void onDaemonChanged();
	void onServiceOwnerChanged(const QString& name, const QString& oldOwner,
		const QString& newOwner);

private:
	void read(const QString& method);

	QString colorScheme_{QStringLiteral("dark")};
	QString mainColor_{QStringLiteral("purple")};
};

} // namespace pane::portal
