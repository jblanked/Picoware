#include "canvas_panel.hpp"
#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QLabel>
#include <QDockWidget>
#include <QMenu>
#include <QRubberBand>
#include <QMainWindow>
#include <QMenuBar>
#include <QMouseEvent>
#include <QScrollArea>
#include <QStatusBar>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWindow>
#include <algorithm>

CanvasPanel::CanvasPanel(QMainWindow *host, const QString &title, const QString &id, QWidget *body, Position position,
                         QWidget *footer)
    : QFrame(host), host(host), position(position), footer(footer) {
    setObjectName(id);
    setWindowTitle(title);
    setAttribute(Qt::WA_StyledBackground);
    setProperty("canvasPanel", true);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(2, 2, 2, 2);
    outer->setSpacing(0);
    auto *header = new QWidget;
    header->setObjectName("PanelHeader");
    auto *row = new QHBoxLayout(header);
    row->setContentsMargins(3, 2, 3, 2);
    row->setSpacing(2);
    handle = new QLabel(title);
    handle->setObjectName("PanelHandle");
    handle->setCursor(Qt::OpenHandCursor);
    handle->setToolTip("Drag to move. Release at a highlighted editor edge to dock.");
    handle->installEventFilter(this);
    row->addWidget(handle, 1);
    auto button = [&](const QString &symbol, const QString &hint) {
        auto *b = new QToolButton;
        b->setObjectName("PanelButton");
        b->setText(symbol);
        b->setFixedSize(22, 22);
        b->setToolTip(hint);
        b->setAccessibleName(hint);
        row->addWidget(b);
        return b;
    };
    collapseButton = button("▴", "Collapse panel");
    auto *dockButton = button("Dock", "Dock panel");
    dockButton->setFixedWidth(48);
    auto *menu = new QMenu(dockButton);
    for (auto entry : {std::pair{"Dock Left", Qt::LeftDockWidgetArea}, {"Dock Right", Qt::RightDockWidgetArea},
                       {"Dock Top", Qt::TopDockWidgetArea}, {"Dock Bottom", Qt::BottomDockWidgetArea}}) {
        menu->addAction(entry.first, this, [this, area = entry.second] { dockAt(area); });
    }
    dockButton->setMenu(menu);
    dockButton->setPopupMode(QToolButton::InstantPopup);
    indicator = new QRubberBand(QRubberBand::Rectangle, host);
    indicator->setAttribute(Qt::WA_TransparentForMouseEvents);
    detachButton = button("↗", "Detach window");
    auto *close = button("×", "Close panel");
    outer->addWidget(header);
    content = new QScrollArea;
    content->setFrameShape(QFrame::NoFrame);
    content->setWidgetResizable(true);
    content->setWidget(body);
    outer->addWidget(content, 1);
    if (footer) {
        auto *actions = new QHBoxLayout;
        actions->setContentsMargins(6, 0, 6, 0);
        actions->addWidget(footer);
        outer->addLayout(actions);
    }
    grip = new QLabel("◢");
    grip->setFixedSize(15, 13);
    grip->setAlignment(Qt::AlignCenter);
    grip->setCursor(Qt::SizeFDiagCursor);
    grip->setToolTip("Drag to resize this panel");
    grip->installEventFilter(this);
    outer->addWidget(grip, 0, Qt::AlignRight);
    toggle = new QAction(title, this);
    toggle->setCheckable(true);
    connect(toggle, &QAction::toggled, this, [this](bool visible) {
        if (visible && firstOpen) {
            firstOpen = false;
            dockAt(this->position == Position::Help ? Qt::RightDockWidgetArea : Qt::BottomDockWidgetArea);
        } else {
            // The other views can take the panel's space while it is closed.
            if (visible && dock && (this->position==Position::Nodes ||
                                    (this->host->centralWidget() && this->position==Position::Help))) {
                const QSize previous=dock->size();
                QTimer::singleShot(0,dock,[this,previous]{restoreDockExtent(previous);});
            }
            syncVisibility();
        }
    });
    connect(close, &QToolButton::clicked, this, [this] { toggle->setChecked(false); });
    connect(collapseButton, &QToolButton::clicked, this, [this] { setCollapsed(!collapsed); });
    connect(detachButton, &QToolButton::clicked, this, [this] { setDetached(!isWindow() && !dock); });
    connect(qApp, &QApplication::focusChanged, this, [this](QWidget *, QWidget *now) {
        if (now && isAncestorOf(now) && !isWindow() && !dock) raise();
    });
    resetPanel();
}

QRect CanvasPanel::workspaceBounds() const {
    QRect area = host->rect();
    int top = host->menuBar()->geometry().bottom();
    for (auto *bar : host->findChildren<QToolBar *>(QString(), Qt::FindDirectChildrenOnly))
        if (!bar->isHidden() && host->toolBarArea(bar) == Qt::TopToolBarArea)
            top = qMax(top, bar->geometry().bottom());
    area.setTop(top + 6);
    area.setBottom(host->statusBar()->geometry().top() - 5);
    return area.adjusted(8, 0, -8, 0);
}

QRect CanvasPanel::canvasBounds() const {
    QRect views;
    if (auto *canvas = host->centralWidget(); canvas && canvas->objectName() == "AssetCanvas")
        views = canvas->geometry().adjusted(0, 0, 0, -56); // Keep the navigation bar clear.
    for (auto *view : host->findChildren<QDockWidget *>(QString(), Qt::FindDirectChildrenOnly)) {
        if ((view->objectName() == "SceneViewport" || view->objectName() == "LayoutMap") &&
            !view->isFloating() && !view->isHidden())
            views = views.united(view->geometry());
    }
    const QRect workspace = workspaceBounds();
    return views.isEmpty() ? workspace : workspace.intersected(views.adjusted(8, 0, -8, 0));
}

Qt::DockWidgetArea CanvasPanel::dropArea(QPoint global) const {
    const QRect bounds = workspaceBounds();
    const QPoint point = host->mapFromGlobal(global);
    if (!bounds.adjusted(-8, -4, 8, 4).contains(point)) return Qt::NoDockWidgetArea;
    const int left = point.x() - bounds.left(), right = bounds.right() - point.x();
    const int top = point.y() - bounds.top(), bottom = bounds.bottom() - point.y();
    const int distance = std::min({left, right, top, bottom});
    if (distance > 28) return Qt::NoDockWidgetArea;
    if (distance == left) return Qt::LeftDockWidgetArea;
    if (distance == right) return Qt::RightDockWidgetArea;
    return distance == top ? Qt::TopDockWidgetArea : Qt::BottomDockWidgetArea;
}

void CanvasPanel::previewDock(Qt::DockWidgetArea area) {
    if (area == Qt::NoDockWidgetArea) {
        indicator->hide();
        return;
    }
    QRect rect = workspaceBounds();
    const int width = qMin(panelSize.width(), rect.width() / 3);
    const int height = qMin(panelSize.height(), rect.height() / 3);
    if (area == Qt::LeftDockWidgetArea) rect.setWidth(width);
    if (area == Qt::RightDockWidgetArea) rect.setLeft(rect.right() - width + 1);
    if (area == Qt::TopDockWidgetArea) rect.setHeight(height);
    if (area == Qt::BottomDockWidgetArea) rect.setTop(rect.bottom() - height + 1);
    indicator->setGeometry(rect);
    indicator->show();
    indicator->raise();
}

void CanvasPanel::dockAt(Qt::DockWidgetArea area, bool restoreLayout) {
    if (dock && host->dockWidgetArea(dock) == area) return;
    setDetached(false);
    requestedArea = area;
    dock = new QDockWidget(windowTitle(), host);
    dock->setObjectName("Dock_" + objectName());
    if (position==Position::Help) dock->setMinimumSize(264,184);
    if (position==Position::Nodes && (area==Qt::TopDockWidgetArea || area==Qt::BottomDockWidgetArea))
        dock->setMinimumHeight(274);
    dock->setFeatures(QDockWidget::NoDockWidgetFeatures);
    dock->toggleViewAction()->setVisible(false);
    auto *emptyTitle = new QWidget;
    // Give the hidden native title a valid minimum size hint during docking.
    auto *titleLayout = new QVBoxLayout(emptyTitle);
    titleLayout->setContentsMargins(0, 0, 0, 0);
    emptyTitle->setFixedHeight(0);
    dock->setTitleBarWidget(emptyTitle);
    dock->setWidget(this);
    // Both scene views are native right-area docks. Put the tool beside them.
    QDockWidget *neighbor = nullptr;
    if (area == Qt::RightDockWidgetArea) {
        for (auto *other : host->findChildren<QDockWidget *>(QString(), Qt::FindDirectChildrenOnly)) {
            if (other == dock || host->dockWidgetArea(other) != area || other->isFloating()) continue;
            if (host->centralWidget() && other->isHidden()) continue;
            if (other->objectName().startsWith("Dock_")) { neighbor = other; break; }
            if (!neighbor || (!other->isHidden() && (neighbor->isHidden() || other->x() > neighbor->x())))
                neighbor = other;
        }
    }
    if (neighbor)
        host->splitDockWidget(neighbor, dock, neighbor->objectName().startsWith("Dock_") ? Qt::Vertical : Qt::Horizontal);
    else
        host->addDockWidget(area, dock);
    detachButton->setText("↙");
    detachButton->setToolTip("Return to canvas");
    detachButton->setAccessibleName(detachButton->toolTip());
    collapseButton->hide();
    setCollapsed(false);
    syncVisibility();
    if (!restoreLayout) {
        const bool side = area == Qt::LeftDockWidgetArea || area == Qt::RightDockWidgetArea;
        const QRect bounds = workspaceBounds();
        int extent = side ? qMin(panelSize.width(), bounds.width()/3) : qMin(panelSize.height(), bounds.height()/3);
        if (position == Position::Nodes)
            extent = side ? bounds.width()*2/5 : qBound(284, bounds.height()/2, 340);
        if (position == Position::Help)
            extent = side ? qBound(310, bounds.width()*3/8, 480) : qBound(220, bounds.height()/2, 350);
        // The views also live in docks. Give them the remaining space explicitly.
        QList<QDockWidget *> docks{dock};
        QList<int> sizes{qMax(1, extent)};
        QList<QDockWidget *> views;
        int remaining = (side ? host->width() : bounds.height()) - extent;
        for (auto *other : host->findChildren<QDockWidget *>(QString(), Qt::FindDirectChildrenOnly)) {
            if (other == dock || other->isHidden() || other->isFloating()) continue;
            if (other->objectName() == "SceneViewport" || other->objectName() == "LayoutMap")
                views.append(other);
            else if (other->objectName().startsWith("Dock_")) {
                const auto edge = host->dockWidgetArea(other);
                if (side == (edge == Qt::LeftDockWidgetArea || edge == Qt::RightDockWidgetArea)) {
                    const int size = side ? other->width() : other->height();
                    docks.append(other);
                    sizes.append(size);
                    remaining -= size;
                }
            }
        }
        for (auto *view : views) {
            docks.append(view);
            sizes.append(qMax(1, remaining / (side ? int(views.size()) : 1)));
        }
        host->resizeDocks(docks, sizes, side ? Qt::Horizontal : Qt::Vertical);
    }
}

void CanvasPanel::restoreDockExtent(QSize size) {
    if (!dock || dock->isHidden()) return;
    const bool side=requestedArea==Qt::LeftDockWidgetArea || requestedArea==Qt::RightDockWidgetArea;
    host->resizeDocks({dock},{side ? size.width() : size.height()},side ? Qt::Horizontal : Qt::Vertical);
}

void CanvasPanel::syncDock() {
    // Restoring the 3D workspace can revive an older dock location or visibility.
    if (dock) dockAt(requestedArea);
    syncVisibility();
}

void CanvasPanel::leaveDock() {
    if (!dock) return;
    setParent(host, Qt::Widget);
    host->removeDockWidget(dock);
    dock->setObjectName({});
    dock->deleteLater();
    dock = nullptr;
    requestedArea = Qt::NoDockWidgetArea;
    collapseButton->show();
}

void CanvasPanel::setDefaultSize(QSize size) {
    if (placed || dock || isWindow() || panelSize == size) return;
    panelSize = size;
    fitToCanvas();
}

void CanvasPanel::fitToCanvas() {
    if (isWindow() || dock) return;
    const QRect area = canvasBounds();
    if (area.width() <= 0 || area.height() <= 0) return;
    int w = qMin(panelSize.width(), area.width());
    const bool compactLibrary = position == Position::Library && host->width() <= 1100;
    if (!placed && compactLibrary)
        w = qMin(w, qMax(226, host->width() / 4 - 14));
    if (!placed)
        w = qMin(area.width(), qMax(w, handle->parentWidget()->sizeHint().width() + 6));
    int available = area.height();
    if (!placed && host->centralWidget() && host->centralWidget()->objectName() == "AssetCanvas")
        available = qMax(110, available - (position == Position::Inspector ? 92 : 56));
    if (!placed && position == Position::Library)
        available = qMax(110, available - (compactLibrary ? 92 : 56) - 56);
    const int h = qMin(collapsed ? layout()->minimumSize().height() : panelSize.height(), available);
    const int dx = area.width() - w, dy = area.height() - h;
    int x = qRound(dx * anchor.x()), y = qRound(dy * anchor.y());
    if (!placed) {
        // Leave the selected-object tool and orientation gizmo reachable above the panels.
        x = position == Position::Inspector ? dx : 0;
        if (position == Position::Library) {
            auto *browser = host->findChild<QFrame *>("SceneObjects", Qt::FindDirectChildrenOnly);
            x = qMin(dx, qMax(238, browser ? browser->width() + 10 : 0));
        }
        y = qMin(dy, position == Position::Inspector ? 92 : 56);
        if (position == Position::Nodes) { x = dx / 2; y = dy; }
        if (position == Position::Help) { x = dx; y = dy / 2; }
        if (compactLibrary) {
            // Leave the map center available as a drop target below the browser header.
            x = 0;
            y = qMin(dy, 92);
        }
    }
    setGeometry(QRect(area.topLeft() + QPoint(x, y), QSize(w, h)));
}

void CanvasPanel::resetPanel() {
    setDetached(false);
    placed = false;
    firstOpen = position == Position::Nodes || position == Position::Help;
    panelSize = position == Position::Browser ? QSize(228, 244) :
                position == Position::Nodes ? QSize(990, 510) :
                position == Position::Help ? QSize(880, 630) :
                position == Position::Library ? QSize(296, 486) : QSize(242, 442);
    setCollapsed(false);
    toggle->setChecked(position == Position::Browser);
    syncVisibility();
}

void CanvasPanel::setCompactLibraryOpen(bool open) {
    if (compactLibraryOpen == open) return;
    compactLibraryOpen = open;
    if (open && !collapsed) {
        setCollapsed(true);
        autoCollapsed = true;
    } else if (!open && autoCollapsed) {
        setCollapsed(false);
    }
}

void CanvasPanel::setCollapsed(bool value) {
    autoCollapsed = false;
    collapsed = value;
    content->setVisible(!value);
    if (footer) footer->setVisible(!value);
    grip->setVisible(!value && !dock);
    collapseButton->setText(value ? "▾" : "▴");
    const QString hint = value ? "Expand panel" : "Collapse panel";
    collapseButton->setToolTip(hint);
    collapseButton->setAccessibleName(hint);
    if (isWindow()) resize(panelSize.width(), value ? layout()->minimumSize().height() : panelSize.height());
    else fitToCanvas();
}

void CanvasPanel::setDetached(bool detached) {
    if (!dock && isWindow() == detached) return;
    const QPoint global = mapToGlobal(QPoint());
    leaveDock();
    setParent(host, detached ? Qt::Tool | Qt::FramelessWindowHint : Qt::Widget);
    const QString hint = detached ? "Return to canvas" : "Detach window";
    detachButton->setText(detached ? "↙" : "↗");
    detachButton->setToolTip(hint);
    detachButton->setAccessibleName(hint);
    if (detached) move(global);
    setCollapsed(collapsed);
    syncVisibility();
}

void CanvasPanel::setWorkspaceActive(bool value) {
    active = value;
    syncVisibility();
}

void CanvasPanel::open() {
    setCollapsed(false);
    toggle->setChecked(true);
    syncVisibility();
    if (dock) dock->raise();
    QWidget *target = window();
    if (target->isMinimized()) target->showNormal();
    if (!target->isActiveWindow()) {
        target->raise();
        target->activateWindow();
    }
}

void CanvasPanel::syncVisibility() {
    fitToCanvas();
    if (dock) dock->setVisible(active && toggle->isChecked());
    setVisible(active && toggle->isChecked());
    if (!isHidden()) raise();
}

bool CanvasPanel::eventFilter(QObject *watched, QEvent *event) {
    if (watched != handle && watched != grip) return false;
    if (event->type() == QEvent::MouseButtonPress) {
        auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() != Qt::LeftButton) return false;
        raise();
        dragStart = mouse->globalPosition().toPoint();
        dragGeometry = geometry();
        handleOffset = dragStart - mapToGlobal(QPoint());
        dragging = true;
        moved = false;
        if (watched == handle && isWindow() && QGuiApplication::platformName().startsWith("wayland") && windowHandle() && windowHandle()->startSystemMove())
            dragging = false;
        return true;
    }
    if (event->type() == QEvent::MouseButtonRelease && dragging) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        dragging = false;
        previewDock(Qt::NoDockWidgetArea);
        if (QWidget::mouseGrabber() == handle) handle->releaseMouse();
        const auto area = dropArea(mouse->globalPosition().toPoint());
        if (moved && watched == handle && area != Qt::NoDockWidgetArea) dockAt(area);
        return true;
    }
    if (event->type() != QEvent::MouseMove || !dragging) return false;
    auto *mouse = static_cast<QMouseEvent *>(event);
    if (!(mouse->buttons() & Qt::LeftButton)) return false;
    const QPoint delta = mouse->globalPosition().toPoint() - dragStart;
    if (watched == handle) {
        if (!moved && delta.manhattanLength() < QApplication::startDragDistance()) return true;
        moved = true;
        if (dock) {
            setDetached(false);
            handle->grabMouse();
            dragGeometry.moveTopLeft(host->mapFromGlobal(dragStart - handleOffset));
        }
        previewDock(dropArea(mouse->globalPosition().toPoint()));
    }
    if (watched == grip) {
        panelSize = (dragGeometry.size() + QSize(delta.x(), delta.y())).expandedTo(QSize(180, 110));
        if (isWindow()) { resize(panelSize); return true; }
    } else if (isWindow()) {
        move(dragGeometry.topLeft() + delta);
        return true;
    }
    const QRect area = canvasBounds();
    const QPoint local = dragGeometry.topLeft() - area.topLeft() + (watched == handle ? delta : QPoint());
    if (watched == grip)
        panelSize = panelSize.boundedTo(QSize(area.width() - local.x(), area.height() - local.y()));
    const int dx = qMax(1, area.width() - panelSize.width());
    const int dy = qMax(1, area.height() - (collapsed ? height() : panelSize.height()));
    anchor = {qBound(0., double(local.x()) / dx, 1.), qBound(0., double(local.y()) / dy, 1.)};
    placed = true;
    fitToCanvas();
    return true;
}

void CanvasPanel::closeEvent(QCloseEvent *event) {
    toggle->setChecked(false);
    event->accept();
}

QVariantMap CanvasPanel::state() const {
    QVariantMap values{{"visible", toggle->isChecked()}, {"size", panelSize}, {"anchor", anchor}, {"placed", placed},
                       {"dockArea", int(dock ? host->dockWidgetArea(dock) : Qt::NoDockWidgetArea)},
                       {"collapsed", collapsed && !autoCollapsed}, {"window", isWindow() ? saveGeometry() : QByteArray()}};
    if (firstOpen) values.insert("firstOpen",true);
    return values;
}

void CanvasPanel::restore(const QVariantMap &values) {
    if (values.isEmpty()) return;
    firstOpen = values.value("firstOpen").toBool();
    panelSize = values.value("size", panelSize).toSize().expandedTo(QSize(180, 110));
    anchor = values.value("anchor").toPointF();
    placed = values.value("placed").toBool();
    if (!placed && position == Position::Library && panelSize == QSize(248, 354))
        panelSize = QSize(296, 486);
    setCollapsed(values.value("collapsed").toBool());
    const int area = values.value("dockArea").toInt();
    if (area == Qt::LeftDockWidgetArea || area == Qt::RightDockWidgetArea ||
        area == Qt::TopDockWidgetArea || area == Qt::BottomDockWidgetArea) {
        toggle->setChecked(values.value("visible").toBool());
        dockAt(Qt::DockWidgetArea(area), true);
    } else {
        restoreDock(values.value("visible").toBool(), values.value("window").toByteArray());
    }
}

void CanvasPanel::restoreDock(bool visible, const QByteArray &floatingGeometry) {
    setDetached(!floatingGeometry.isEmpty());
    if (isWindow()) restoreGeometry(floatingGeometry);
    toggle->setChecked(visible);
    syncVisibility();
}
