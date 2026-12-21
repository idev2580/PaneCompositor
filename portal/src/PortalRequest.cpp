// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/portal/PortalRequest.hpp"

#include <QDBusConnection>

namespace pane::portal {

PortalRequest::PortalRequest(const QDBusObjectPath& path,
	std::function<void()> onClose, QObject* parent)
	: QObject{parent}, path_{path}, onClose_{std::move(onClose)} {
	if (!path_.path().isEmpty()) {
		registered_ = QDBusConnection::sessionBus().registerObject(path_.path(),
			this, QDBusConnection::ExportAllSlots);
	}
}

PortalRequest::~PortalRequest() {
	if (registered_) {
		QDBusConnection::sessionBus().unregisterObject(path_.path());
		registered_ = false;
	}
}

void PortalRequest::Close() {
	if (onClose_) {
		auto cb = std::move(onClose_);
		cb();
	}
}

} // namespace pane::portal
