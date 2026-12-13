#include "selection_view.hpp"
#include <QApplication>
#include <QContextMenuEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QDragEnterEvent>
#include <QMimeData>

void SelectionView::setSelectTool(SelectTool next) {
    cancelRegion();
    tool = next;
    update();
}

void SelectionView::cancelRegion() {
    if (!drawingRegion()) return;
    button = Qt::NoButton;
    points.clear();
    update();
}

QPainterPath SelectionView::region() const {
    QPainterPath path;
    if (gesture == SelectTool::Box)
        path.addRect(QRectF(points.first(), points.last()).normalized());
    else {
        path.addPolygon(points);
        path.closeSubpath();
    }
    return path;
}

void SelectionView::extend(QPointF point) {
    if (gesture == SelectTool::Box && points.size() > 1)
        points.last() = point;
    else if (points.last() != point)
        points.append(point);
}

void SelectionView::drawSelectionRegion(QPainter &p) const {
    if (!drawingRegion()) return;
    p.save();
    p.setPen(QPen(QColor("#ffe29b"), 1, Qt::DashLine));
    p.setBrush(QColor(255, 226, 155, 38));
    p.drawPath(region());
    p.restore();
}

bool SelectionView::event(QEvent *event) {
    if (editingGesture && event->type() == QEvent::MouseButtonPress &&
        static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton) editingGesture(true);
    if (editingGesture && event->type() == QEvent::MouseButtonRelease &&
        static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton && !drawingRegion()) {
        const bool handled = QWidget::event(event);
        editingGesture(false);
        return handled;
    }
    switch (event->type()) {
    case QEvent::MouseButtonPress: {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        suppressContext = false;
        if (drawingRegion()) {
            suppressContext = mouse->button() == Qt::RightButton;
            cancelRegion();
            return true;
        }
        const auto mods = mouse->modifiers();
        const bool quickLasso = mouse->button() == Qt::RightButton && mods.testFlag(Qt::ControlModifier);
        if (!selectRegion || mouse->buttons() != mouse->button() ||
            (!quickLasso && (tool == SelectTool::Pointer || mouse->button() != Qt::LeftButton)))
            break;
        setFocus(Qt::MouseFocusReason);
        button = mouse->button();
        gesture = quickLasso ? SelectTool::Lasso : tool;
        if (quickLasso)
            operation = mods.testFlag(Qt::ShiftModifier) ? SelectOperation::Subtract : SelectOperation::Add;
        else if (mods.testFlag(Qt::ControlModifier))
            operation = SelectOperation::Subtract;
        else
            operation = mods.testFlag(Qt::ShiftModifier) ? SelectOperation::Add : SelectOperation::Replace;
        suppressContext = quickLasso;
        points = {mouse->position()};
        update();
        return true;
    }
    case QEvent::MouseMove:
        if (drawingRegion()) {
            extend(static_cast<QMouseEvent *>(event)->position());
            update();
            return true;
        }
        break;
    case QEvent::MouseButtonRelease: {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        if (!drawingRegion() || mouse->button() != button) break;
        extend(mouse->position());
        const QRectF bounds = points.boundingRect();
        QSet<int> hits;
        if (qMax(bounds.width(), bounds.height()) < QApplication::startDragDistance()) {
            const int hit = hitAt(mouse->position());
            if (hit >= 0) hits.insert(hit);
        } else {
            hits = objectsInRegion(region());
        }
        cancelRegion();
        selectRegion(hits, operation);
        if (editingGesture) editingGesture(false);
        return true;
    }
    case QEvent::ContextMenu:
        if (suppressContext && static_cast<QContextMenuEvent *>(event)->reason() == QContextMenuEvent::Mouse)
            return true;
        break;
    case QEvent::KeyPress:
        if (drawingRegion() && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape) {
            cancelRegion();
            return true;
        }
        break;
    case QEvent::Wheel:
        if (drawingRegion()) return true;
        break;
    case QEvent::FocusOut:
    case QEvent::Hide:
    case QEvent::UngrabMouse:
        if (editingGesture) editingGesture(false);
        cancelRegion();
        break;
    default:
        break;
    }
    return QWidget::event(event);
}

void SelectionView::dragEnterEvent(QDragEnterEvent *e) {
    if (place && e->mimeData()->hasFormat(sceneAssetMime)) e->acceptProposedAction();
}

void SelectionView::dragMoveEvent(QDragMoveEvent *e) {
    if (place && e->mimeData()->hasFormat(sceneAssetMime) && placementAt(e->position()))
        e->acceptProposedAction();
}

void SelectionView::dropEvent(QDropEvent *e) {
    if (!place || !e->mimeData()->hasFormat(sceneAssetMime)) return;
    if (const auto point = placementAt(e->position()))
        if (place(QString::fromUtf8(e->mimeData()->data(sceneAssetMime)), *point))
            e->acceptProposedAction();
}
