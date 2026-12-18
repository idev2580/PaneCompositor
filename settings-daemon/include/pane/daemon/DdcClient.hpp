#pragma once

#include <QList>
#include <QObject>
#include <QString>

#include <optional>

namespace pane::daemon {

// Asynchronous client for ddcutil-service (com.ddcutil.DdcutilService on
// the session bus, D-Bus activated). Controls external monitors over
// DDC/CI; VCP feature 0x10 is brightness. Displays are addressed by their
// base64 EDID, which survives the libddcutil display numbering changing.
// ddcutil-service needs the i2c-dev module and /dev/i2c-* access; when it
// is missing or lacks permission, no displays are reported.
class DdcClient : public QObject {
	Q_OBJECT

public:
	struct Display {
		QString edid;
		QString manufacturerId;
		QString model;
		QString serial;
		std::optional<unsigned> current;
		std::optional<unsigned> max;
	};

	explicit DdcClient(QObject* parent = nullptr);

	void subscribe();
	// Runs Detect and then reads VCP 0x10 of every detected display.
	void refresh();
	[[nodiscard]] const QList<Display>& displays() const { return displays_; }
	[[nodiscard]] const Display* display(const QString& edid) const;
	void setBrightness(const QString& edid, double fraction);

signals:
	void displaysChanged();
	void brightnessChanged(const QString& edid);

private slots:
	void onVcpValueChanged(int displayNumber, const QString& edid,
		uchar vcpCode, ushort value, const QString& clientName,
		const QString& clientContext, uint flags);
	void onConnectedDisplaysChanged(
		const QString& edid, int eventType, uint flags);

private:
	void readBrightness(const QString& edid);

	QList<Display> displays_;
};

} // namespace pane::daemon
