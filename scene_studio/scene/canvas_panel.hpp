#pragma once
#include <QFrame>
#include <QVariantMap>

class QAction;
class QLabel;
class QDockWidget;
class QRubberBand;
class QMainWindow;
class QScrollArea;
class QToolButton;

class CanvasPanel : public QFrame {
  public:
    enum class Position { Browser, Library, Inspector, Nodes, Help };
    CanvasPanel(QMainWindow *host, const QString &title, const QString &id, QWidget *body, Position position,
                QWidget *footer = nullptr);
    QAction *toggleAction() const { return toggle; }
    void open();
    bool isCanvasOverlay() const { return !dock && !isWindow() && isVisible(); }
    bool isExpandedOverlay() const { return isCanvasOverlay() && !collapsed; }
    void setCompactLibraryOpen(bool open);
    void setWorkspaceActive(bool active);
    void resetPanel();
    void setDefaultSize(QSize size);
    void syncDock();
    void restoreDockExtent(QSize size);
    bool ownsDock(QDockWidget *widget) const { return widget == dock; }
    void fitToCanvas();
    QVariantMap state() const;
    void restore(const QVariantMap &state);
    void restoreDock(bool visible, const QByteArray &floatingGeometry);

  protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

  private:
    QRect workspaceBounds() const;
    QRect canvasBounds() const;
    Qt::DockWidgetArea dropArea(QPoint global) const;
    void previewDock(Qt::DockWidgetArea area);
    void dockAt(Qt::DockWidgetArea area, bool restoreLayout = false);
    void leaveDock();
    QDockWidget *dock = nullptr;
    Qt::DockWidgetArea requestedArea = Qt::NoDockWidgetArea;
    bool firstOpen = false;
    QRubberBand *indicator;
    QPoint handleOffset;
    bool moved = false;
    void setDetached(bool detached);
    void setCollapsed(bool collapsed);
    void syncVisibility();
    QMainWindow *host;
    Position position;
    QAction *toggle;
    QLabel *handle, *grip;
    QScrollArea *content;
    QWidget *footer;
    QToolButton *collapseButton, *detachButton;
    QSize panelSize;
    QPointF anchor;
    QPoint dragStart;
    QRect dragGeometry;
    bool compactLibraryOpen = false, autoCollapsed = false;
    bool active = true, collapsed = false, dragging = false, placed = false;
};
