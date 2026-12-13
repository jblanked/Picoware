#pragma once
#include <QPainterPath>
#include <QSet>
#include <QWidget>
#include <QVector3D>
#include <optional>
#include <functional>

inline constexpr char sceneAssetMime[] = "application/x-pico-scene-asset";

enum class SelectTool { Pointer, Box, Lasso };
enum class SelectOperation { Replace, Add, Subtract };

class SelectionView : public QWidget {
  public:
    struct BrushCursor { QPointF center; double radius; };
    std::optional<BrushCursor> terrainCursor;
    std::function<int()> duplicate;
    std::function<void(bool)> editingGesture;
    std::function<bool(const QString &, QVector3D)> place;
    virtual std::optional<QVector3D> groundAt(QPointF pixel) const { return placementAt(pixel); }
    SelectTool selectTool() const { return tool; }
    void setSelectTool(SelectTool tool);
    QSet<int> selectedObjects;
    std::function<void(const QSet<int> &, SelectOperation)> selectRegion;

  protected:
    virtual std::optional<QVector3D> placementAt(QPointF pixel) const = 0;
    void dragEnterEvent(QDragEnterEvent *) override;
    void dragMoveEvent(QDragMoveEvent *) override;
    void dropEvent(QDropEvent *) override;
    bool event(QEvent *event) override;
    void drawSelectionRegion(QPainter &painter) const;
    void cancelRegion();
    bool showHandles() const { return tool == SelectTool::Pointer && !drawingRegion(); }
    bool drawingRegion() const { return button != Qt::NoButton; }
    virtual int hitAt(QPointF pixel) const = 0;
    virtual QSet<int> objectsInRegion(const QPainterPath &path) const = 0;

  private:
    QPainterPath region() const;
    void extend(QPointF point);
    SelectTool tool = SelectTool::Pointer, gesture = SelectTool::Pointer;
    SelectOperation operation = SelectOperation::Replace;
    Qt::MouseButton button = Qt::NoButton;
    QPolygonF points;
    bool suppressContext = false;
};
