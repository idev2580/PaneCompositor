// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/BrightnessService.hpp"

#include "pane/daemon/BacklightMonitor.hpp"
#include "pane/daemon/BrightnessScale.hpp"
#include "pane/daemon/CompositorClient.hpp"
#include "pane/daemon/DdcClient.hpp"
#include "pane/daemon/MonitorId.hpp"
#include "pane/daemon/OutputKind.hpp"
#include "pane/daemon/SettingsStore.hpp"

#include <QDebug>

#include <algorithm>
#include <cmath>

namespace pane::daemon {
namespace {

// Lowest brightness the panel can set (docs/design/ControlPanel.md D42).
constexpr double minimumBrightness = 0.01;

QString labelFor(const QString& output, const QVariantMap& info) {
	const QString model = info.value(QStringLiteral("model")).toString();
	const QString make = info.value(QStringLiteral("make")).toString();
	const QString name = QStringList{make, model}.join(QLatin1Char(' ')).trimmed();
	return name.isEmpty() ? output : name + QStringLiteral(" (") + output + QLatin1Char(')');
}

// Both sides read the monitor's EDID: the compositor reports model and
// serial, ddcutil-service reports model_name and serial_number. A serial
// match is exact; without serials, a model that only one DDC display
// carries is accepted.
QString matchDdc(const QVariantMap& info, const QList<DdcClient::Display>& displays) {
	const QString model = info.value(QStringLiteral("model")).toString();
	const QString serial = info.value(QStringLiteral("serial")).toString();
	if (model.isEmpty()) {
		return {};
	}
	QString modelOnly;
	int modelMatches = 0;
	for (const DdcClient::Display& display : displays) {
		if (display.model != model) {
			continue;
		}
		if (!serial.isEmpty() && display.serial == serial) {
			return display.edid;
		}
		modelOnly = display.edid;
		++modelMatches;
	}
	return modelMatches == 1 ? modelOnly : QString{};
}

} // namespace

BrightnessService::BrightnessService(
	CompositorClient* client, SettingsStore* store, QObject* parent)
	: QObject{parent}, client_{client}, store_{store}, ddc_{new DdcClient{this}},
	  backlightMonitor_{new BacklightMonitor{this}} {
	connect(backlightMonitor_, &BacklightMonitor::changed, this,
		&BrightnessService::backlightChanged);
	connect(ddc_, &DdcClient::displaysChanged, this, [this] {
		rebuild();
		emit DevicesChanged();
	});
	connect(ddc_, &DdcClient::brightnessChanged, this, [this](const QString& edid) {
		restoreStored();
		for (const Entry& each : entries_) {
			if (each.edid == edid) {
				emit BrightnessChanged(each.output);
			}
		}
	});
	ddc_->subscribe();
}

void BrightnessService::refresh() {
	// Take in an external change whose event is still queued; the reset
	// below would otherwise make that event look like no change.
	if (backlight_) {
		backlightChanged(backlight_->name());
	}
	backlight_ = BacklightDevice::find();
	lastBacklight_.reset();
	if (backlight_) {
		qInfo() << "Brightness: backlight device" << backlight_->name();
		lastBacklight_ = backlight_->brightness();
	}
	rebuild();
	emit DevicesChanged();
	ddc_->refresh();
}

void BrightnessService::stepBrightness(double delta) {
	if (entries_.isEmpty()) {
		return;
	}
	QString targetOutput;
	for (const Entry& each : entries_) {
		if (each.internal) {
			targetOutput = each.output;
			break;
		}
	}
	if (targetOutput.isEmpty()) {
		targetOutput = entries_.first().output;
	}
	const double current = GetBrightness(targetOutput);
	if (current < 0.0) {
		return;
	}
	const double next =
		std::round(std::clamp(current + delta, minimumBrightness, 1.0) * 100.0) /
		100.0;
	SetBrightness(targetOutput, next);
}

void BrightnessService::rebuild() {
	QList<Entry> next;
	for (const QString& output : client_->outputs()) {
		const QVariantMap info = client_->outputInfo(output);
		Entry candidate{output, labelFor(output, info),
			MonitorId::fromInfo(output, info),
			OutputKind::isInternalConnector(output), {}};
		if (candidate.internal) {
			if (backlight_) {
				next.append(candidate);
			}
			continue;
		}
		candidate.edid = matchDdc(info, ddc_->displays());
		if (!candidate.edid.isEmpty()) {
			next.append(candidate);
		}
	}
	// Monitors that disappeared get their stored value again next time.
	QSet<QString> present;
	for (const Entry& each : next) {
		present.insert(each.monitorId);
	}
	restored_.intersect(present);
	entries_ = next;
	restoreStored();
}

void BrightnessService::restoreStored() {
	for (const Entry& each : entries_) {
		if (restored_.contains(each.monitorId)) {
			continue;
		}
		std::optional<double> stored = store_->brightness(each.monitorId);
		if (!stored) {
			restored_.insert(each.monitorId);
			continue;
		}
		// A value stored before the 1% floor (D42) may be 0.
		stored = std::max(*stored, minimumBrightness);
		if (each.edid.isEmpty()) {
			backlight_->setBrightness(*stored);
			lastBacklight_ = backlight_->brightness();
			restored_.insert(each.monitorId);
			emit BrightnessChanged(each.output);
			continue;
		}
		const DdcClient::Display* display = ddc_->display(each.edid);
		if (display && display->max) {
			// Mark first: setBrightness re-enters through brightnessChanged.
			restored_.insert(each.monitorId);
			ddc_->setBrightness(each.edid, *stored);
		}
	}
}

void BrightnessService::backlightChanged(const QString& name) {
	if (!backlight_ || name != backlight_->name()) {
		return;
	}
	const std::optional<double> value = backlight_->brightness();
	if (!value || value == lastBacklight_) {
		return;
	}
	lastBacklight_ = value;
	for (const Entry& each : entries_) {
		if (each.edid.isEmpty()) {
			// Stored like a value set from the panel, so restoring after a
			// reboot or reconnect keeps it (D48).
			store_->setBrightness(each.monitorId, *value);
			store_->save();
			emit BrightnessChanged(each.output);
		}
	}
}

const BrightnessService::Entry* BrightnessService::entry(const QString& output) const {
	for (const Entry& each : entries_) {
		if (each.output == output) {
			return &each;
		}
	}
	return nullptr;
}

QList<QVariantMap> BrightnessService::GetDevices() {
	QList<QVariantMap> result;
	for (const Entry& each : entries_) {
		result.append(QVariantMap{
			{QStringLiteral("output"), each.output},
			{QStringLiteral("label"), each.label},
			{QStringLiteral("kind"),
				each.edid.isEmpty() ? QStringLiteral("backlight") : QStringLiteral("ddc")},
			{QStringLiteral("internal"), each.internal},
		});
	}
	return result;
}

double BrightnessService::GetBrightness(const QString& output) {
	const Entry* found = entry(output);
	if (!found) {
		return -1.0;
	}
	if (found->edid.isEmpty()) {
		return backlight_ ? backlight_->brightness().value_or(-1.0) : -1.0;
	}
	const DdcClient::Display* display = ddc_->display(found->edid);
	if (!display || !display->current || !display->max) {
		return -1.0;
	}
	return BrightnessScale::toFraction(*display->current, *display->max);
}

bool BrightnessService::SetBrightness(const QString& output, double value) {
	const Entry* found = entry(output);
	if (!found || value < 0.0 || value > 1.0) {
		return false;
	}
	// The lowest brightness offered is 1%, never a dark screen (D42).
	value = std::max(value, minimumBrightness);
	const Entry target = *found;
	if (target.edid.isEmpty()) {
		if (!backlight_ || !backlight_->setBrightness(value)) {
			return false;
		}
		lastBacklight_ = backlight_->brightness();
		emit BrightnessChanged(target.output);
	} else {
		const DdcClient::Display* display = ddc_->display(target.edid);
		if (!display || !display->max) {
			return false;
		}
		ddc_->setBrightness(target.edid, value);
	}
	store_->setBrightness(target.monitorId, value);
	store_->save();
	return true;
}

} // namespace pane::daemon
