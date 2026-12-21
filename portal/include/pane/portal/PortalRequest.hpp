// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QDBusObjectPath>
#include <QObject>

#include <functional>

namespace pane::portal {

// Exported at a client-chosen request object path (org.freedesktop.impl.portal.Request)
// so xdg-desktop-portal can cancel an in-flight consent dialog or capture.
class PortalRequest final : public QObject {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.Request")

public:
	PortalRequest(const QDBusObjectPath& path, std::function<void()> onClose,
		QObject* parent = nullptr);
	~PortalRequest() override;

	[[nodiscard]] const QDBusObjectPath& path() const noexcept { return path_; }

public Q_SLOTS:
	void Close();

private:
	QDBusObjectPath path_;
	std::function<void()> onClose_;
	bool registered_{};
};

} // namespace pane::portal
