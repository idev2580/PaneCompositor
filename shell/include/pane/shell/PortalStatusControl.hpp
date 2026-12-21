// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

namespace pane::shell {

// Subscribes to org.pane.Portal.Sessions (/org/pane/Portal/Sessions) so the
// shell TopBar displays active ScreenCast / RemoteDesktop sessions and lets
// the user stop them immediately.
class PortalStatusControl final : public QObject {
	Q_OBJECT
	Q_PROPERTY(QVariantList sessions READ sessions NOTIFY changed)
	Q_PROPERTY(int activeCount READ activeCount NOTIFY changed)
	Q_PROPERTY(bool hasScreenCast READ hasScreenCast NOTIFY changed)
	Q_PROPERTY(bool hasRemoteDesktop READ hasRemoteDesktop NOTIFY changed)

public:
	explicit PortalStatusControl(QObject* parent = nullptr);

	[[nodiscard]] QVariantList sessions() const { return sessions_; }
	[[nodiscard]] int activeCount() const noexcept {
		return static_cast<int>(sessions_.size());
	}
	[[nodiscard]] bool hasScreenCast() const noexcept {
		return hasScreenCast_;
	}
	[[nodiscard]] bool hasRemoteDesktop() const noexcept {
		return hasRemoteDesktop_;
	}

	Q_INVOKABLE void refresh();
	Q_INVOKABLE void stopSession(const QString& id);
	Q_INVOKABLE void stopAll();

	void setSessionsForTest(const QVariantList& sessions);

Q_SIGNALS:
	void changed();

private Q_SLOTS:
	void onActiveSessionsChanged();
	void onServiceOwnerChanged(const QString& name, const QString& oldOwner,
		const QString& newOwner);

private:
	void applySessions(const QVariantList& list);

	QVariantList sessions_;
	bool hasScreenCast_{};
	bool hasRemoteDesktop_{};
};

} // namespace pane::shell
