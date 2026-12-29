// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "ButtonPress.hpp"
#include "ClickAreaWindow.hpp"
#include <QContextMenuEvent>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QLineF>
#include <QMetaProperty>
#include <QMouseEvent>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStyleHints>
#include <QTimer>
#include <QTouchEvent>
#include <qqml.h>

namespace pane {

class ClickArea : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(bool pressed READ pressed NOTIFY pressedChanged)
    Q_PROPERTY(bool holdCommitted READ holdCommitted NOTIFY holdCommittedChanged)
    Q_PROPERTY(bool mousePressed READ mousePressed NOTIFY pressedChanged)
    Q_PROPERTY(QQuickItem* target READ target WRITE setTarget NOTIFY targetChanged)
    Q_PROPERTY(Mode mode READ mode WRITE setMode NOTIFY modeChanged)
    Q_PROPERTY(bool middleEnabled READ middleEnabled WRITE setMiddleEnabled NOTIFY middleEnabledChanged)
    Q_PROPERTY(bool dragging READ dragging NOTIFY previewChanged)
    Q_PROPERTY(qreal previewPosition READ previewPosition NOTIFY previewChanged)
public:
    enum Mode { Normal, TouchOnly, Switch, Combo, SpinUp, SpinDown, Reorder };
    Q_ENUM(Mode)

    ClickArea() {
        updateButtons();
        setAcceptTouchEvents(true);
        hold_.setSingleShot(true);
        hold_.setTimerType(Qt::PreciseTimer);
        connect(&hold_, &QTimer::timeout, this, &ClickArea::timeout);
        connect(this, &QQuickItem::enabledChanged, this, &ClickArea::cancel);
        connect(this, &QQuickItem::visibleChanged, this, &ClickArea::cancel);
        connect(this, &QQuickItem::windowChanged, this, [this](QQuickWindow* w) {
            touches_ = ClickAreaWindow::get(w);
            cancel();
        });
    }
    bool pressed() const { return button_ != Qt::NoButton; }
    bool holdCommitted() const { return heldDevice_ != nullptr; }
    bool mousePressed() const { return !device_ && button_ == Qt::LeftButton; }
    bool dragging() const { return dragging_; }
    qreal previewPosition() const { return preview_; }
    QQuickItem* target() const { return target_; }
    Mode mode() const { return mode_; }
    bool middleEnabled() const { return middle_; }
    void setMiddleEnabled(bool enabled) {
        if (middle_ == enabled) return;
        middle_ = enabled;
        updateButtons();
        Q_EMIT middleEnabledChanged();
    }
    void setMode(Mode mode) {
        if (mode_ == mode) return;
        QPointer<ClickArea> self(this);
        cancel();
        if (!self) return;
        mode_ = mode;
        updateButtons();
        Q_EMIT modeChanged();
    }
    void setTarget(QQuickItem* item) {
        if (target_ == item) return;
        QPointer<ClickArea> self(this);
        QPointer<QQuickItem> next(item);
        cancel();
        if (!self) return;
        item = next;
        for (const auto& connection : targetConnections_) disconnect(connection);
        targetConnections_.clear();
        target_ = item;
        if (item) {
            targetConnections_ << connect(item, &QObject::destroyed, this, [this] {
                QPointer<ClickArea> guard(this);
                cancel();
                if (guard) Q_EMIT targetChanged();
            }) << connect(item, &QQuickItem::enabledChanged, this, &ClickArea::cancel)
               << connect(item, &QQuickItem::visibleChanged, this, &ClickArea::cancel)
               << connect(item, &QQuickItem::windowChanged, this, &ClickArea::cancel);
            // Delegates can be recycled without changing their QObject address.
            const auto* meta = item->metaObject();
            for (const char* name : {"checked", "model", "modelData", "currentIndex", "value", "indicator"}) {
                const auto property = meta->property(meta->indexOfProperty(name));
                if (property.hasNotifySignal())
                    targetConnections_ << connect(item, property.notifySignal(), this,
                        metaObject()->method(metaObject()->indexOfSlot("cancel()")));
            }
        }
        Q_EMIT targetChanged();
    }

Q_SIGNALS:
    void pressedChanged();
    void holdCommittedChanged();
    void targetChanged();
    void modeChanged();
    void middleEnabledChanged();
    void previewChanged();
    void clicked(Qt::MouseButton button);
    void contextRequested();
    void middleClicked();
    void reorderStarted(QPointF position);
    void reorderMoved(QPointF position);
    void reorderFinished();
    void reorderCanceled();

private Q_SLOTS:
    void cancel() {
        QPointer<ClickArea> self(this);
        releaseHold();
        if (self) finish(Qt::NoButton);
    }

private:
    void releaseHold() {
        if (!holdCommitted()) return;
        heldDevice_ = nullptr;
        setKeepTouchGrab(false);
        Q_EMIT holdCommittedChanged();
    }
    void updateButtons() {
        Qt::MouseButtons buttons;
        if (mode_ == Normal || mode_ == Reorder) {
            buttons = Qt::LeftButton | Qt::RightButton;
            if (middle_) buttons |= Qt::MiddleButton;
        }
        setAcceptedMouseButtons(buttons);
    }
    bool usable() const {
        if (!window() || !isVisible() || !isEnabled()) return false;
        if (!target_) return mode_ == Normal || mode_ == Reorder || mode_ == TouchOnly;
        return target_->window() == window() && target_->isEnabled() && target_->isVisible();
    }
    void begin(const QPointF& position, Qt::MouseButton button,
               const QPointingDevice* device = nullptr, int id = -1) {
        if (pressed() || forwarding_ || !usable()) return;
        const auto* hints = QGuiApplication::styleHints();
        distance_ = hints->startDragDistance();
        interval_ = hints->mousePressAndHoldInterval();
        if (!candidate_.start(id, position.x(), position.y(), 0, contains(position), interval_, distance_)) return;
        origin_ = last_ = position;
        button_ = button;
        device_ = device;
        id_ = id;
        pressWindow_ = window();
        pressWindow_->installEventFilter(this);
        if (mode_ == Switch) {
            indicator_ = target_->property("indicator").value<QQuickItem*>();
            if (indicator_ && !indicator_->contains(mapToItem(indicator_, position))) indicator_ = nullptr;
            checked_ = target_->property("checked").toBool();
        }
        elapsed_.start();
        if (device || (mode_ == Reorder && button == Qt::LeftButton)) hold_.start(interval_);
        Q_EMIT pressedChanged();
    }
    void timeout() {
        if (!pressed() || !usable()) return cancel();
        const auto ms = elapsed_.elapsed();
        if (candidate_.expiry(ms) != ButtonPress::Result::Right) {
            if (candidate_.active()) hold_.start(qMax<qint64>(1, interval_ - ms));
            return;
        }
        if (mode_ != Reorder) return finish(Qt::RightButton, mode_ == Normal);
        armed_ = true;
        if (device_) setKeepTouchGrab(true);
        else setKeepMouseGrab(true);
        Q_EMIT reorderStarted(last_);
    }
    void finish(Qt::MouseButton button, bool keepContact = false) {
        if (!pressed()) return;
        QPointer<ClickArea> self(this);
        const auto destination = target_;
        const bool automatic = destination != nullptr;
        const auto scene = pressWindow_;
        const auto mode = mode_;
        const auto position = last_;
        const bool reorder = armed_, moved = moved_, preview = dragging_;
        hold_.stop();
        candidate_.cancel();
        if (pressWindow_) pressWindow_->removeEventFilter(this);
        pressWindow_ = nullptr;
        indicator_ = nullptr;
        // A passive DragHandler or Flickable may still be watching the same
        // point. Only reserve it once a normal button's hold actually fired.
        if (keepContact) {
            heldDevice_ = device_;
            heldId_ = id_;
        }
        device_ = nullptr;
        button_ = Qt::NoButton;
        armed_ = moved_ = dragging_ = false;
        setKeepTouchGrab(holdCommitted());
        setKeepMouseGrab(false);
        Q_EMIT pressedChanged();
        if (self && keepContact && holdCommitted()) Q_EMIT holdCommittedChanged();
        if (self && preview) Q_EMIT previewChanged();
        if (self && reorder) {
            if (moved && button != Qt::NoButton) return Q_EMIT reorderFinished();
            Q_EMIT reorderCanceled();
        }
        if (!self || button == Qt::NoButton || !scene || scene != window() || mode != mode_
            || (automatic && !destination) || destination != target_ || !usable() || pressed()) return;
        if (button == Qt::MiddleButton) {
            if (middle_) Q_EMIT middleClicked();
        } else if (!destination) {
            Q_EMIT clicked(button);
        } else if (button == Qt::RightButton) {
            Q_EMIT contextRequested();
        } else if (mode == Combo || mode == SpinUp || mode == SpinDown) {
            forwardClick(position);
        } else if (!QMetaObject::invokeMethod(destination, "click", Qt::DirectConnection)) {
            qWarning("ClickArea target must implement click()");
        }
    }
    void forwardClick(const QPointF& position) {
        QPointer<ClickArea> self(this);
        const auto item = target_;
        const auto scene = QPointer<QQuickWindow>(window());
        const auto local = mapToItem(item, position);
        const auto windowPos = mapToScene(position);
        const auto global = mapToGlobal(position);
        forwarding_ = true;
        for (auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
            if (!item || !scene || item->window() != scene) break;
            QMouseEvent event(type, local, windowPos, global, Qt::LeftButton,
                type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(item, &event);
        }
        if (self) forwarding_ = false;
    }
    // The window filter sees uncompressed coordinates before Flickable can
    // take the grab. Only horizontal indicator motion owns a Switch drag.
    void move(const QPointF& position) {
        if (!pressed()) return;
        const bool changed = last_ != position;
        last_ = position;
        const auto delta = position - origin_;
        if (armed_) {
            if (QLineF(origin_, position).length() >= distance_) moved_ = true;
            if (moved_ && changed) Q_EMIT reorderMoved(position);
            return;
        }
        if (indicator_ && (dragging_ || (qAbs(delta.x()) >= distance_
                && qAbs(delta.x()) > qAbs(delta.y())))) {
            if (indicator_->width() <= 0) return cancel();
            hold_.stop();
            candidate_.cancel();
            dragging_ = true;
            setKeepTouchGrab(true);
            preview_ = qBound(0., mapToItem(indicator_, position).x() / indicator_->width(), 1.);
            Q_EMIT previewChanged();
        } else if (!candidate_.move(id_, position.x(), position.y(), contains(position))) {
            cancel();
        }
    }
    void update(const QEventPoint& point, bool release) {
        QPointer<ClickArea> self(this);
        if (!dragging_ && !armed_) move(point.lastPosition());
        if (self) move(point.position());
        if (!self || !release || !pressed()) return;
        if (armed_) return finish(Qt::RightButton);
        if (dragging_) {
            const bool rtl = target_->property("mirrored").toBool();
            const auto logical = rtl ? 1. - preview_ : preview_;
            return finish(logical != 0.5 && (logical > 0.5) != checked_ ? Qt::LeftButton : Qt::NoButton);
        }
        const auto ms = device_ || (mode_ == Reorder && mousePressed()) ? elapsed_.elapsed() : 0;
        const auto result = candidate_.release(id_, last_.x(), last_.y(), ms, contains(last_));
        finish(result == ButtonPress::Result::Right ? Qt::RightButton :
               result == ButtonPress::Result::Left ? button_ : Qt::NoButton);
    }
    static bool fromTouchscreen(const QMouseEvent* event) {
        return event->pointingDevice()->type() == QInputDevice::DeviceType::TouchScreen;
    }
    bool event(QEvent* event) override {
        // Qt sends a separate context event even after a handled right press.
        // Don't let it open an editor menu underneath a popup delegate.
        if (event->type() == QEvent::ContextMenu && acceptedMouseButtons().testFlag(Qt::RightButton)
            && static_cast<QContextMenuEvent*>(event)->reason() == QContextMenuEvent::Mouse) {
            event->accept();
            return true;
        }
        return QQuickItem::event(event);
    }
    void mousePressEvent(QMouseEvent* event) override {
        if (!fromTouchscreen(event)) begin(event->position(), event->button());
    }
    void mouseDoubleClickEvent(QMouseEvent* event) override { mousePressEvent(event); }
    void mouseMoveEvent(QMouseEvent* event) override {
        if (!fromTouchscreen(event) && !device_) update(event->point(0), false);
    }
    void mouseReleaseEvent(QMouseEvent* event) override {
        if (!fromTouchscreen(event) && !device_ && button_ == event->button()) update(event->point(0), true);
    }
    void mouseUngrabEvent() override { if (!device_) finish(Qt::NoButton); }
    bool eventFilter(QObject* receiver, QEvent* event) override {
        if (receiver != pressWindow_) return false;
        // Keyboard focus may leave a non-activating bar while the touch grab
        // is still valid. Only hiding or losing the grab ends that contact.
        if (event->type() == QEvent::Hide) {
            cancel();
        } else if (device_ && (event->type() == QEvent::TouchCancel || event->type() == QEvent::TouchBegin)) {
            cancel();
        } else if (device_ && event->type() == QEvent::TouchUpdate) {
            auto* touch = static_cast<QTouchEvent*>(event);
            const auto* point = touch->pointById(id_);
            if (touch->pointingDevice() != device_ || !point || touch->pointCount() != 1) cancel();
            else move(mapFromGlobal(point->globalPosition()));
        }
        return false;
    }
    void touchEvent(QTouchEvent* event) override {
        event->accept();
        if (touches_) touches_->accepted(*event);
        if (holdCommitted()) {
            const auto* point = event->pointById(heldId_);
            if (event->type() == QEvent::TouchCancel || (event->pointingDevice() == heldDevice_
                && (event->type() == QEvent::TouchEnd || (point && point->state() == QEventPoint::Released))))
                releaseHold();
            return;
        }
        if (event->type() == QEvent::TouchBegin && event->pointCount() == 1 && touches_ && !touches_->multiple) {
            const auto& point = event->point(0);
            begin(point.position(), Qt::LeftButton, event->pointingDevice(), point.id());
        } else if (device_) {
            const auto* point = event->pointById(id_);
            if (!point || event->pointCount() != 1 || event->type() == QEvent::TouchCancel) cancel();
            else update(*point, point->state() == QEventPoint::Released);
        }
    }
    void touchUngrabEvent() override {
        if (holdCommitted()) releaseHold();
        else if (device_) cancel();
    }

    QPointer<ClickAreaWindow> touches_;
    QPointer<QQuickWindow> pressWindow_;
    QPointer<QQuickItem> target_, indicator_;
    QList<QMetaObject::Connection> targetConnections_;
    const QPointingDevice* device_ = nullptr;
    const QPointingDevice* heldDevice_ = nullptr;
    int heldId_ = -1;
    ButtonPress candidate_;
    QElapsedTimer elapsed_;
    QTimer hold_;
    QPointF origin_, last_;
    Qt::MouseButton button_ = Qt::NoButton;
    Mode mode_ = Normal;
    int id_ = -1, distance_ = 0, interval_ = 0;
    qreal preview_ = 0;
    bool middle_ = false, forwarding_ = false, dragging_ = false, checked_ = false;
    bool armed_ = false, moved_ = false;
};

static void registerClickArea() {
    // Expose QQuickItem::activeFocusOnTab (Qt Quick 2.1) to Pane.Input 1.0.
    qmlRegisterRevision<QQuickItem, 1>("Pane.Input", 1, 0);
    qmlRegisterType<ClickArea>("Pane.Input", 1, 0, "ClickArea");
}
Q_COREAPP_STARTUP_FUNCTION(registerClickArea)

} // namespace pane

#include "ClickArea.moc"
