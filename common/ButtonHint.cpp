// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "HintBody.hpp"
#include "HintReserve.hpp"
#include <QMouseEvent>
#include <QPointer>
#include <QQuickPaintedItem>
#include <QQmlProperty>
#include <QScreen>
#include <QTimer>
#include <qqml.h>

namespace pane {
// HoverHandler may update during the same touch event that began a hold.
// Observe the original window event before handlers run, even when no hint
// was active yet. Only a genuine pointing device can start the next hover.
class HintInput final : public QObject {
    Q_OBJECT
public:
    static bool fromTouch(QQuickWindow* window) {
        auto* input = window->findChild<HintInput*>(Qt::FindDirectChildrenOnly);
        if (!input) input = new HintInput(window);
        return input->touch_;
    }
private:
    explicit HintInput(QQuickWindow* window) : QObject(window) { window->installEventFilter(this); }
    bool eventFilter(QObject*, QEvent* event) override {
        if (event->type() == QEvent::TouchBegin) touch_ = true;
        if (event->type() == QEvent::MouseMove || event->type() == QEvent::MouseButtonPress)
            touch_ = static_cast<QMouseEvent*>(event)->pointingDevice()->type() == QInputDevice::DeviceType::TouchScreen;
        return false;
    }
    bool touch_ = false;
};

static QString panelRole(QQuickWindow* presenter, QWindow* panel) {
    QVariant role;
    if (presenter && QMetaObject::invokeMethod(presenter, "panelRole", Q_RETURN_ARG(QVariant, role),
        Q_ARG(QVariant, QVariant::fromValue(panel)))) return role.toString();
    return {};
}

static bool menuOpen(QQuickWindow* source) {
    auto* presenter = source->property("hintWindow").value<QQuickWindow*>();
    for (auto* window : QGuiApplication::topLevelWindows()) {
        if (window == source || !window->isVisible() || window->screen() != source->screen()) continue;
        if (window->type() == Qt::Popup && window->transientParent() == source) return true;
        if (panelRole(presenter, window) == QStringLiteral("menu")) return true;
    }
    // Popup.Item does not cause a QWindow::Show event.
    for (auto* object : source->findChildren<QObject*>())
        if (object->inherits("QQuickMenu") && object->property("visible").toBool()) return true;
    return false;
}

class HintBody final : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QQuickItem* source READ source CONSTANT)
    Q_PROPERTY(QString text MEMBER text CONSTANT)
    Q_PROPERTY(QString host MEMBER host CONSTANT)
    Q_PROPERTY(QString pageText READ pageText NOTIFY pageChanged)
    Q_PROPERTY(int page MEMBER page NOTIFY pageChanged)
    Q_PROPERTY(int pageCount READ pageCount CONSTANT)
public:
    HintBody(QQuickItem* source, const QString& title) : text(title), source_(source) {
        setObjectName(QStringLiteral("hintBody"));
        setZ(10000);
        setVisible(false);
        connect(&cycle_, &QTimer::timeout, this, [this] {
            page = (page + 1) % pageCount();
            update();
            Q_EMIT pageChanged();
        });
    }
    QQuickItem* source() const { return source_; }
    int pageCount() const { return pages.count(); }
    QString pageText() const { return pages.page(page); }
    void display(QQuickItem* parent, QRectF rect) {
        setParentItem(parent);
        setSize(rect.size());
        setPosition(rect.topLeft());
        setVisible(true);
        if (pageCount() > 1) cycle_.start(2000);
    }
    void paint(QPainter* painter) override {
        painter->fillRect(boundingRect(), QColor(36, 37, 42));
        painter->setPen(Qt::white);
        pages.draw(painter, page);
    }
    HintPages pages;
    QString text, host;
    int page = 0;
Q_SIGNALS:
    void pageChanged();
private:
    QPointer<QQuickItem> source_;
    QTimer cycle_;
};

class HintSlot : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(QQuickItem* panel READ panel WRITE setPanel NOTIFY panelChanged)
    Q_PROPERTY(bool compact MEMBER compact NOTIFY compactChanged)
    Q_PROPERTY(bool blocked MEMBER blocked NOTIFY blockedChanged)
    Q_PROPERTY(QVariantList extraObstacles MEMBER extraObstacles NOTIFY extraObstaclesChanged)
    Q_PROPERTY(QQuickItem* body READ body NOTIFY bodyChanged)
public:
    HintSlot() {
        resizeSlot();
        qGuiApp->installEventFilter(this);
        connect(this, &HintSlot::compactChanged, this, &HintSlot::resizeSlot);
        connect(this, &HintSlot::panelChanged, this, &HintSlot::dismiss);
        connect(this, &HintSlot::extraObstaclesChanged, this, &HintSlot::dismiss);
        connect(this, &HintSlot::blockedChanged, this, &HintSlot::dismiss);
        connect(this, &HintSlot::visibleChanged, this, &HintSlot::dismiss);
    }
    QQuickItem* panel() const { return panel_; }
    void setPanel(QQuickItem* item) {
        if (panel_ == item) return;
        panel_ = item;
        Q_EMIT panelChanged();
    }
    QQuickItem* body() const { return body_; }
    void setBody(QQuickItem* body) {
        body_ = body;
        Q_EMIT bodyChanged();
    }
    Q_INVOKABLE void dismiss() { Q_EMIT dismissed(); }
    bool compact = false, blocked = false;
    QVariantList extraObstacles;
Q_SIGNALS:
    void panelChanged();
    void compactChanged();
    void blockedChanged();
    void extraObstaclesChanged();
    void bodyChanged();
    void dismissed();
private:
    bool eventFilter(QObject* object, QEvent* event) override {
        if (object == qGuiApp && event->type() == QEvent::ApplicationFontChange) {
            dismiss();
            resizeSlot();
        }
        return false;
    }
    void resizeSlot() { setImplicitHeight(HintPages::height(compact ? 1 : 2)); }
    QPointer<QQuickItem> panel_, body_;
};

// Walk visual children, including delegates whose QObject parent is a model.
// A modal with a dedicated slot takes precedence over the window footer.
static HintSlot* findSlot(QQuickItem* root, QQuickItem* source) {
    if (!root->isVisible()) return nullptr;
    if (auto* slot = qobject_cast<HintSlot*>(root)) {
        auto* panel = slot->panel();
        return !source || !panel || panel == source || panel->isAncestorOf(source) ? slot : nullptr;
    }
    HintSlot* fallback = nullptr;
    for (auto* child : root->childItems()) {
        if (auto* slot = findSlot(child, source)) {
            if (slot->panel()) return slot;
            fallback = slot;
        }
    }
    return fallback;
}

class ButtonHint : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(QQuickItem* source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(QString text MEMBER text_ NOTIFY textChanged)
    Q_PROPERTY(bool active MEMBER active_ NOTIFY activeChanged)
    Q_PROPERTY(QVariant modelKey MEMBER modelKey_ NOTIFY modelKeyChanged)
public:
    ButtonHint() {
        delay_.setSingleShot(true);
        delay_.setTimerType(Qt::PreciseTimer);
        connect(&delay_, &QTimer::timeout, this, &ButtonHint::showHint);
        connect(this, &ButtonHint::textChanged, this, &ButtonHint::restart);
        connect(this, &ButtonHint::activeChanged, this, &ButtonHint::restart);
        connect(this, &ButtonHint::modelKeyChanged, this, &ButtonHint::restart);
        connect(this, &ButtonHint::sourceChanged, this, &ButtonHint::restart);
        connect(this, &ButtonHint::visibleChanged, this, &ButtonHint::restart);
    }
    ~ButtonHint() override { dismiss(); }
    QQuickItem* source() const { return source_; }
    void setSource(QQuickItem* source) {
        if (source_ == source) return;
        if (source_) disconnect(source_, nullptr, this, nullptr);
        source_ = source;
        if (source) {
            connect(source, &QObject::destroyed, this, &ButtonHint::dismiss);
            connect(source, &QQuickItem::windowChanged, this, &ButtonHint::restart);
            connect(source, &QQuickItem::visibleChanged, this, &ButtonHint::restart);
        }
        Q_EMIT sourceChanged();
    }
    Q_INVOKABLE void dismiss() {
        delay_.stop();
        if (!current_.removeOne(this)) return;
        if (qGuiApp) qGuiApp->removeEventFilter(this);
        for (auto c : watches_) disconnect(c);
        watches_.clear();
        window_.clear();
        if (body_) {
            body_->setVisible(false);
            body_->setParentItem(nullptr);
            body_->deleteLater();
            if (slot_ && slot_->body() == body_) slot_->setBody(nullptr);
            if (presenter_) {
                presenter_->hide();
                presenter_->setProperty("body", QVariant::fromValue<QQuickItem*>(nullptr));
            }
        }
        body_.clear();
        slot_.clear();
        presenter_.clear();
    }
Q_SIGNALS:
    void sourceChanged();
    void textChanged();
    void activeChanged();
    void modelKeyChanged();
private:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (watched != window_ && (!slot_ || watched != slot_->window())) {
            if (event->type() == QEvent::Show && watched != presenter_
                && qobject_cast<QWindow*>(watched)) dismiss();
            return false;
        }
        switch (event->type()) {
        case QEvent::TouchBegin:
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick:
        case QEvent::Wheel:
        case QEvent::KeyPress:
        case QEvent::Leave:
        case QEvent::Hide:
        case QEvent::Resize:
        case QEvent::Close:
        case QEvent::ApplicationFontChange:
            dismiss();
            break;
        default: break;
        }
        return false;
    }
    void restart() {
        dismiss();
        if (!source_ || !source_->window() || HintInput::fromTouch(source_->window())) return;
        if (!active_ || text_.isEmpty() || !isVisible() || !source_->isVisible()
            || QGuiApplication::mouseButtons() != Qt::NoButton
            || !source_->window()->isVisible() || menuOpen(source_->window())) return;
        window_ = source_->window();
        releaseWindow(window_);
        current_.append(this);
        qGuiApp->installEventFilter(this);
        watches_ << connect(window_, &QWindow::screenChanged, this, &ButtonHint::dismiss)
                 << connect(window_, &QObject::destroyed, this, &ButtonHint::dismiss);
        sourceRect_ = clippedRect(source_);
        watches_ << connect(window_, &QQuickWindow::afterAnimating, this, [this] {
            if (clippedRect(source_) != sourceRect_ || menuOpen(window_) || (body_ && !validPlacement())) dismiss();
        });
        if (auto* slot = findSlot(window_->contentItem(), source_)) {
            if (slot->blocked) {
                dismiss();
                return;
            }
            watchSlot(slot);
        }
        delay_.start(400);
    }
    void releaseWindow(QQuickWindow* window) {
        const auto owners = current_;
        for (auto* old : owners) {
            if (old != this && (old->window_ == window || (old->slot_ && old->slot_->window() == window)))
                old->dismiss();
        }
    }
    void watchSlot(HintSlot* slot) {
        slot_ = slot;
        watches_ << connect(slot, &HintSlot::dismissed, this, &ButtonHint::dismiss)
                 << connect(slot, &QQuickItem::windowChanged, this, &ButtonHint::dismiss)
                 << connect(slot, &QObject::destroyed, this, &ButtonHint::dismiss);
    }
    static void collect(QQuickItem* item, QList<QRectF>& out) {
        if (!item->isVisible() || item->opacity() <= 0 || qobject_cast<HintBody*>(item)) return;
        QQuickItem* button = nullptr;
        if (auto* hint = qobject_cast<ButtonHint*>(item)) button = hint->source();
        else if (item->inherits("pane::ClickArea") || item->inherits("QQuickAbstractButton")
              || item->inherits("QQuickSlider") || item->inherits("QQuickScrollBar")
              || item->inherits("QQuickTextInput") || item->inherits("QQuickTextEdit")
              || item->inherits("QQuickSpinBox") || item->inherits("QQuickComboBox"))
            button = item;
        if (button) {
            const QRectF rect = clippedRect(button);
            if (!rect.isEmpty()) out.append(rect);
        }
        for (auto* child : item->childItems()) collect(child, out);
    }
    QList<QRectF> obstacles() const {
        QList<QRectF> result;
        collect(slot_->panel() ? slot_->panel() : slot_->window()->contentItem(), result);
        for (const auto& extra : slot_->extraObstacles) result.append(extra.toRectF());
        return result;
    }
    bool validPlacement() const {
        if (presenter_) return presenter_->property("positionTop").toBool() == top_
            && presenter_->property("outputHeight").toInt() == outputHeight_;
        if (!slot_ || !slot_->window() || clippedRect(slot_) != reserved_) return false;
        for (const QRectF& rect : obstacles())
            if (rect.intersects(placed_)) return false;
        return true;
    }
    bool presentBar(QQuickWindow* presenter) {
        top_ = presenter->property("positionTop").toBool();
        outputHeight_ = presenter->property("outputHeight").toInt();
        const QRectF output{0, 0, qreal(window_->width()), qreal(outputHeight_)};
        const QRectF bar{0, top_ ? 0. : output.height() - window_->height(),
                         output.width(), qreal(window_->height())};
        QList<QRectF> occupied;
        HintSlot* fallback = nullptr;
        for (auto* other : QGuiApplication::topLevelWindows()) {
            auto* panel = qobject_cast<QQuickWindow*>(other);
            if (!panel || !panel->isVisible() || panel->screen() != window_->screen()
                || panel == window_ || panel == presenter) continue;
            const QString role = panelRole(presenter, panel);
            if (role == QStringLiteral("menu")) return false;
            if (role == QStringLiteral("center")) {
                const qreal y = top_ ? bar.height() : bar.top() - panel->height();
                occupied << QRectF{(output.width() - panel->width()) / 2, y,
                                   qreal(panel->width()), qreal(panel->height())};
                watches_ << connect(panel, &QWindow::widthChanged, this, &ButtonHint::dismiss)
                         << connect(panel, &QWindow::heightChanged, this, &ButtonHint::dismiss);
            } else if (role != QStringLiteral("reserved")) continue;
            auto* slot = findSlot(panel->contentItem(), nullptr);
            if (!slot || clippedRect(slot).isEmpty()) continue;
            // The transparent part of a full overlay is its dismissal area.
            // Never route a hint there, even while its window is resizing.
            if (role == QStringLiteral("reserved")) occupied << output;
            if (!slot->blocked && (!fallback || panel->isActive())) fallback = slot;
        }
        const auto place = [&](int availableHeight) {
            const auto size = body_->pages.layout(text_, window_->width(), availableHeight);
            return placeHint(output, {}, {}, sourceRect_.translated(bar.topLeft()), occupied, size, bar, top_);
        };
        auto choice = place(outputHeight_ - window_->height() - 4);
        if (choice.host.isEmpty() && !occupied.isEmpty()) {
            // Paginate rather than discard text taller than the remaining strip.
            const auto free = beyondPanels(output, bar, occupied, top_);
            if (free.height() >= HintPages::height(1)) choice = place(qFloor(free.height()));
        }
        if (choice.host.isEmpty()) {
            if (fallback) {
                releaseWindow(fallback->window());
                watchSlot(fallback);
            }
            return false;
        }
        presenter_ = presenter;
        body_->host = choice.host;
        body_->display(presenter->contentItem(), QRectF{{}, choice.rect.size()});
        presenter->setProperty("body", QVariant::fromValue<QQuickItem*>(body_));
        QVariant shown;
        return QMetaObject::invokeMethod(presenter, "present", Q_RETURN_ARG(QVariant, shown),
            Q_ARG(QVariant, QVariant(choice.rect))) && shown.toBool();
    }
    bool presentPanel() {
        if (!slot_ || !slot_->window() || slot_->blocked || !slot_->isVisible()) return false;
        auto* root = slot_->window()->contentItem();
        auto* panel = slot_->panel() ? slot_->panel() : root;
        reserved_ = clippedRect(slot_);
        if (reserved_.isEmpty()) return false;
        auto content = clippedRect(panel);
        content.setBottom(reserved_.top() - 4);
        const bool fromBar = slot_->window() != window_;
        const auto size = body_->pages.layout(text_, qFloor(reserved_.width()), qFloor(reserved_.height()));
        const auto choice = placeHint(root->boundingRect(), fromBar ? QRectF{} : content, reserved_,
            fromBar ? QRectF{} : sourceRect_, obstacles(), size);
        if (choice.host.isEmpty()) return false;
        placed_ = choice.rect;
        body_->host = choice.host;
        auto* parent = choice.host == QStringLiteral("reserved") ? slot_.data() : panel;
        body_->display(parent, parent->mapRectFromScene(choice.rect));
        slot_->setBody(body_);
        return true;
    }
    void showHint() {
        if (!window_ || !source_ || sourceRect_.isEmpty() || sourceRect_ != clippedRect(source_)
            || HintInput::fromTouch(window_) || menuOpen(window_)) {
            dismiss();
            return;
        }
        body_ = new HintBody(source_, text_);
        body_->setParent(this);
        QQmlProperty::write(body_, QStringLiteral("Accessible.description"), text_, qmlContext(this));
        auto* presenter = window_->property("hintWindow").value<QQuickWindow*>();
        if (presenter && presentBar(presenter)) return;
        if (!presentPanel()) dismiss();
    }
    inline static QList<ButtonHint*> current_;
    QList<QMetaObject::Connection> watches_;
    QPointer<QQuickItem> source_;
    QPointer<QQuickWindow> window_, presenter_;
    QPointer<HintSlot> slot_;
    QPointer<HintBody> body_;
    QString text_;
    QVariant modelKey_;
    bool active_ = false, top_ = true;
    int outputHeight_ = 0;
    QRectF sourceRect_, reserved_, placed_;
    QTimer delay_;
};

static void registerHints() {
    qmlRegisterType<ButtonHint>("Pane.Input", 1, 0, "ButtonHint");
    qmlRegisterType<HintSlot>("Pane.Input", 1, 0, "HintSlot");
}
Q_COREAPP_STARTUP_FUNCTION(registerHints)
} // namespace pane

#include "ButtonHint.moc"
