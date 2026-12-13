#pragma once
#include "document.hpp"
#include <QPainter>
#include <functional>
#include <optional>

enum class TransformTool { Move, Rotate, Scale };

// Directions are screen-space guides for the positive world axes. The map
// leaves Y empty because height is perpendicular to its editing plane.
struct GizmoFrame {
    QPointF pivot, x, y, z;
    double unitsPerPixel;
    QVector3D right{1, 0, 0}, up{0, 0, -1};
    QVector3D forward{};
    QPointF perspectiveOffset{};
    double perspectiveDepth = 0;
    QRectF viewport;
    bool yawOnly = false;
    QQuaternion scaleOrientation;
    std::optional<double> startHeading;
    QPointF projectAxis(QVector3D v) const {
        return QPointF(QVector3D::dotProduct(v, right), -QVector3D::dotProduct(v, up)) -
               perspectiveOffset * QVector3D::dotProduct(v, forward);
    }
};

class TransformGizmo {
  public:
    double angleStep = 0;
    TransformTool currentTool() const { return tool; }
    void setTool(TransformTool next);
    void paint(QPainter &p, const GizmoFrame &frame) const;
    bool press(const GizmoFrame &frame, int index, const Object &object, QPointF pixel);
    bool pressStart(const GizmoFrame &frame, QPointF pixel);
    void move(QPointF pixel);
    void release() { drag.reset(); }
    bool active() const { return drag.has_value(); }
    std::function<void(int, const Object &)> apply;

  private:
    enum Handle { None, X, Y, Z, Trackball, Size };
    Handle hit(const GizmoFrame &frame, QPointF pixel, double &phase) const;
    struct Drag {
        Handle handle;
        GizmoFrame frame;
        int index;
        Object start;
        QPointF press;
        double phase;
        double rotation = 0;
        QQuaternion freeRotation;
        QVector3D lastBall;
    };
    TransformTool tool = TransformTool::Move;
    std::optional<Drag> drag;
};

// Signed axis numbers are ±1 for X, ±2 for Y and ±3 for Z.
void drawOrientation(QPainter &p, QPointF center, const QQuaternion &worldToView);
int orientationAxisAt(QPointF offset, const QQuaternion &worldToView);
