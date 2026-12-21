// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/portal/ConsentWindow.hpp"

#include "pane/portal/ColorSchemeClient.hpp"
#include "pane/portal/ConsentDialogController.hpp"

#include <LayerShellQt/Window>
#include <QQmlApplicationEngine>
#include <QQuickWindow>

namespace pane::portal {

ConsentWindow::ConsentWindow(QQmlApplicationEngine& engine,
	ConsentDialogController& controller, ColorSchemeClient& colors,
	QObject* parent)
	: QObject{parent},
	  engine_{engine},
	  controller_{controller},
	  colors_{colors} {}

bool ConsentWindow::load() {
	engine_.setInitialProperties({
		{QStringLiteral("controller"), QVariant::fromValue(&controller_)},
		{QStringLiteral("colors"), QVariant::fromValue(&colors_)},
	});
	engine_.loadFromModule(
		QStringLiteral("PanePortal"), QStringLiteral("ConsentDialog"));
	if (engine_.rootObjects().isEmpty()) {
		return false;
	}
	window_ = qobject_cast<QQuickWindow*>(engine_.rootObjects().constFirst());
	if (!window_) {
		return false;
	}
	configureLayer();
	connect(&controller_, &ConsentDialogController::changed, this,
		&ConsentWindow::sync);
	connect(window_, &QWindow::visibleChanged, this, [this](bool visible) {
		if (!visible && controller_.active()) {
			controller_.cancel();
		}
	});
	sync();
	return true;
}

void ConsentWindow::configureLayer() {
	using Layer = LayerShellQt::Window;
	auto* layer = Layer::get(window_);
	layer->setScope(QStringLiteral("pane-portal"));
	layer->setLayer(Layer::LayerOverlay);
	layer->setKeyboardInteractivity(Layer::KeyboardInteractivityExclusive);
	layer->setAnchors(Layer::Anchors{Layer::AnchorTop} | Layer::AnchorBottom |
		Layer::AnchorLeft | Layer::AnchorRight);
	layer->setDesiredSize(QSize{0, 0});
	layer->setExclusiveZone(-1);
	layer->setWantsToBeOnActiveScreen(true);
}

void ConsentWindow::sync() {
	if (!window_) {
		return;
	}
	if (controller_.active() && !window_->isVisible()) {
		window_->show();
		window_->requestActivate();
	} else if (!controller_.active() && window_->isVisible()) {
		window_->hide();
	}
}

} // namespace pane::portal
