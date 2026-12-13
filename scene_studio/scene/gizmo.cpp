#include "gizmo.hpp"
#include <QtMath>
#include <algorithm>
#include <array>
#include <cmath>

namespace {
constexpr double length = 43;
constexpr double radius = 36;
const QPointF scaleDirection(0.70710678, -0.70710678);
double norm(QPointF p) { return std::hypot(p.x(), p.y()); }
double cross(QPointF a, QPointF b) { return a.x() * b.y() - a.y() * b.x(); }
const QVector3D axes[] = {{1,0,0}, {0,1,0}, {0,0,1}};
const QColor colors[] = {QColor("#ff887c"), QColor("#92e88d"), QColor("#83bdff")};
QPointF scaleGuide(const GizmoFrame &f, int axis) {
    auto project = [&](int i) {
        const auto v = f.projectAxis(f.scaleOrientation.rotatedVector(axes[i]));
        return norm(v) < .04 ? QPointF{} : v / norm(v);
    };
    // Place the visible axes first. In a straight-on view the third axis may
    // project to a point, or two axes may share the same screen direction.
    auto fits = [&](QPointF dir) {
        return f.viewport.isEmpty() || f.viewport.adjusted(8,8,-8,-8).contains(f.pivot + dir * (length + 10));
    };
    QPointF guides[3];
    for (int i : {0, 2, 1}) {
        const auto dir = project(i);
        if (dir.isNull() || !fits(dir)) continue;
        bool overlaps = false;
        for (auto used : guides)
            if (!used.isNull() && norm(dir - used) * length < 22) overlaps = true;
        if (!overlaps) guides[i] = dir;
    }
    for (int i : {0, 2, 1}) {
        if (!guides[i].isNull()) continue;
        QPointF chosen;
        double best = -1.;
        for (int k = 0; k < 24; ++k) {
            const double angle = qDegreesToRadians(k * 15.);
            const QPointF candidate(std::cos(angle), std::sin(angle));
            double gap = 2.;
            for (auto used : guides)
                if (!used.isNull()) gap = std::min(gap, norm(candidate - used));
            if (fits(candidate) && gap >= .5) gap += 2.;
            if (gap > best) { best = gap; chosen = candidate; }
        }
        guides[i] = chosen;
    }
    return guides[axis];
}
constexpr int ringSteps = 72;
constexpr double tau = 6.283185307179586;
QPointF ringPoint(const GizmoFrame &f, int axis, double theta) {
    return radius * (f.projectAxis(axes[(axis + 1) % 3]) * std::cos(theta) +
                     f.projectAxis(axes[(axis + 2) % 3]) * std::sin(theta));
}
QVector3D ballPoint(const GizmoFrame &f, QPointF delta) {
    delta /= radius;
    const double r = norm(delta);
    if (r > 1)
        delta /= r;
    const auto toward = QVector3D::crossProduct(f.right, f.up);
    return (f.right * delta.x() - f.up * delta.y() +
            toward * std::sqrt(std::max(0., 1. - QPointF::dotProduct(delta, delta)))).normalized();
}
}

void TransformGizmo::setTool(TransformTool next) {
    release();
    tool = next;
}

TransformGizmo::Handle TransformGizmo::hit(const GizmoFrame &f, QPointF pixel, double &phase) const {
    const QPointF d = pixel - f.pivot;
    if (tool == TransformTool::Rotate) {
        Handle best = None;
        double distance = 6;
        for (int axis = 0; axis < 3; ++axis) {
            if (f.yawOnly && axis != 1) continue;
            QPointF a = ringPoint(f, axis, 0);
            for (int k = 1; k <= ringSteps; ++k) {
                const QPointF b = ringPoint(f, axis, tau * k / ringSteps);
                const QPointF edge = b - a;
                const double squared = QPointF::dotProduct(edge, edge);
                const double t = squared > 1e-8 ?
                    std::clamp(QPointF::dotProduct(d - a, edge) / squared, 0., 1.) : 0.;
                const double gap = norm(d - a - edge * t);
                if (gap < distance) {
                    distance = gap;
                    best = static_cast<Handle>(X + axis);
                    phase = tau * (k - 1 + t) / ringSteps;
                }
                a = b;
            }
        }
        if (f.yawOnly) return best;
        if (norm(d) < 6)
            return Trackball;
        return best != None ? best : norm(d) < radius ? Trackball : None;
    }
    if (tool == TransformTool::Scale) {
        if (norm(d) <= 9) return Size;
        Handle best = None;
        double distance = 10;
        for (int axis = 0; axis < 3; ++axis) {
            const auto dir = scaleGuide(f,axis);
            const double gap = norm(d-dir*length);
            if (!dir.isNull() && gap < distance) {
                best = static_cast<Handle>(X+axis);
                distance = gap;
            }
        }
        return best;
    }
    // Leave the central grip free for the existing unconstrained drag.
    if (norm(d) < 11)
        return None;
    for (Handle h : {X, Y, Z}) {
        const QPointF dir = h == X ? f.x : h == Y ? f.y : f.z;
        if (!dir.isNull() &&
            norm(d - dir * std::clamp(QPointF::dotProduct(d, dir), 9., length + 10)) <= 7)
            return h;
    }
    return None;
}

void TransformGizmo::paint(QPainter &p, const GizmoFrame &f) const {
    p.save();
    p.translate(f.pivot);
    p.setRenderHint(QPainter::Antialiasing);
    const QColor outline("#18212a"), accent("#ffe390");
    auto line = [&](QPointF end, QColor color) {
        p.setPen(QPen(outline, 5, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(), end);
        p.setPen(QPen(color, 2.5, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(), end);
    };
    if (tool != TransformTool::Rotate) {
        auto arrow = [&](QPointF dir, const QColor &color, const QString &label) {
            if (dir.isNull())
                return;
            const QPointF tip = dir * length, normal(-dir.y(), dir.x());
            line(tip, color);
            p.setBrush(color);
            p.setPen(QPen(outline, 1));
            if (tool == TransformTool::Scale)
                p.drawRect(QRectF(tip-QPointF(5,5),QSizeF(10,10)));
            else
                p.drawPolygon(QPolygonF{tip, tip - dir * 10 + normal * 5, tip - dir * 10 - normal * 5});
            const QPointF caption = tip + dir * 10;
            p.setBrush(outline);
            p.drawEllipse(caption, 7, 7);
            p.setPen(color);
            p.drawText(QRectF(caption.x() - 8, caption.y() - 8, 16, 16), Qt::AlignCenter, label);
        };
        QFont font = p.font();
        font.setPixelSize(10);
        font.setBold(true);
        p.setFont(font);
        const QPointF directions[] = {f.x,f.y,f.z};
        for (int axis = 0; axis < 3; ++axis)
            arrow(tool == TransformTool::Scale ? scaleGuide(f,axis) : directions[axis],
                  colors[axis],QStringLiteral("XYZ")[axis]);
    } else {
        p.setBrush(Qt::NoBrush);
        for (int axis = 0; axis < 3; ++axis) {
            if (f.yawOnly && axis != 1) continue;
            QPolygonF ring;
            for (int k = 0; k < ringSteps; ++k)
                ring << ringPoint(f, axis, tau * k / ringSteps);
            p.setPen(QPen(outline, 4));
            p.drawPolygon(ring);
            p.setPen(QPen(colors[axis], 2));
            p.drawPolygon(ring);
        }
    }
    p.setPen(QPen(outline, 1.5));
    if (f.startHeading) {
        const auto tip=ringPoint(f,1,qDegreesToRadians(90.-*f.startHeading));
        line(tip,accent);
        p.setPen(QPen(outline,1.5));
        p.setBrush(accent);
        p.drawEllipse(tip,5,5);
    } else if (tool == TransformTool::Scale) {
        p.setBrush(accent);
        p.drawRect(QRectF(-5,-5,10,10));
    } else {
        p.setBrush(Qt::white);
        p.drawEllipse(QPointF(), 3, 3);
    }
    p.restore();
}

bool TransformGizmo::press(const GizmoFrame &f, int index, const Object &object, QPointF pixel) {
    double phase = 0;
    const Handle h = hit(f, pixel, phase);
    if (h == None)
        return false;
    const QPointF radial = pixel - f.pivot;
    drag = Drag{h, f, index, object, pixel, phase, 0, {}, ballPoint(f, radial)};
    return true;
}

bool TransformGizmo::pressStart(const GizmoFrame &f,QPointF pixel) {
    if (!f.startHeading || tool!=TransformTool::Rotate) return false;
    double phase=qDegreesToRadians(90.-*f.startHeading);
    if (norm(pixel-f.pivot)>13 && hit(f,pixel,phase)!=Y) return false;
    Object start;
    start.angle=*f.startHeading;
    drag=Drag{Y,f,-1,start,pixel,phase};
    return true;
}

void TransformGizmo::move(QPointF pixel) {
    if (!drag || !apply)
        return;
    Drag &d = *drag;
    const QPointF delta = pixel - d.press;
    Object result = d.start;
    if (d.handle == Trackball) {
        const auto ball = ballPoint(d.frame, pixel - d.frame.pivot);
        if (ball == d.lastBall)
            return;
        d.freeRotation = (QQuaternion::rotationTo(d.lastBall, ball) * d.freeRotation).normalized();
        d.lastBall = ball;
        result.setOrientation(d.freeRotation * d.start.orientation());
    } else if (tool == TransformTool::Rotate) {
        const int axis = d.handle - X;
        const QPointF a = d.frame.projectAxis(axes[(axis + 1) % 3]);
        const QPointF b = d.frame.projectAxis(axes[(axis + 2) % 3]);
        const double det = cross(a, b);
        // The center arrow aims at the pointer. The ring turns by a relative angle.
        const bool aim=d.frame.startHeading && norm(d.press-d.frame.pivot)<=13;
        if (aim && norm(delta)<4) return;
        if (std::abs(det) < 0.18) {
            // Seen edge-on, the ring becomes a line. Scrub along its tangent.
            QPointF tangent = b * std::cos(d.phase) - a * std::sin(d.phase);
            if (norm(tangent) < 0.1)
                tangent = norm(a) > norm(b) ? a : b;
            d.rotation = QPointF::dotProduct(delta, tangent / norm(tangent)) / radius;
        } else {
            const QPointF relative = pixel - d.frame.pivot;
            if (norm(relative) < 3)
                return;
            const double phase = std::atan2(cross(a, relative) / det, cross(relative, b) / det);
            const QPointF initial = d.press - d.frame.pivot;
            const double startPhase = aim ? d.phase : std::atan2(cross(a, initial) / det, cross(initial, b) / det);
            d.rotation = phase - startPhase;
        }
        double degrees = qRadiansToDegrees(d.rotation);
        if (angleStep) degrees = std::round(degrees / angleStep) * angleStep;
        if (d.frame.startHeading)
            result.angle=degrees==0 ? d.start.angle : std::remainder(d.start.angle-degrees,360.);
        else if (degrees == 0)
            result = d.start;
        else
            result.setOrientation(QQuaternion::fromAxisAndAngle(axes[axis], degrees) *
                                  d.start.orientation());
    } else if (tool == TransformTool::Scale) {
        const bool uniform = d.handle == Size;
        const int axis = d.handle - X;
        const auto dir = uniform ? scaleDirection : scaleGuide(d.frame,axis);
        const double factor = 1. + QPointF::dotProduct(delta,dir)/length;
        if (uniform) {
            const auto limits = std::minmax_element(result.scale.begin(),result.scale.end());
            const double ratio = std::clamp(factor,.1 / *limits.first,8. / *limits.second);
            for (double &value : result.scale) value = std::clamp(value*ratio,.1,8.);
        } else {
            result.scale[axis] = std::clamp(result.scale[axis]*factor,.1,8.);
        }
    } else {
        const QPointF dir = d.handle == X ? d.frame.x : d.handle == Y ? d.frame.y : d.frame.z;
        double &value = d.handle == X ? result.position.rx() :
                        d.handle == Z ? result.position.ry() : result.height;
        const auto axis = axes[d.handle-X];
        const double offset = QPointF::dotProduct(delta, dir) * d.frame.unitsPerPixel;
        double gain = norm(d.frame.projectAxis(axis));
        if (d.frame.perspectiveDepth > 0) {
            // Invert the projected displacement at the new depth. A constant
            // pixel scale makes an arrow moving away lag behind the pointer.
            gain -= offset * QVector3D::dotProduct(axis, d.frame.forward) / d.frame.perspectiveDepth;
            if (gain <= 0) return; // Beyond this axis's vanishing point.
        }
        const double limit = d.handle == Y ? heightLimit : worldRadius;
        value = std::clamp(value + offset / gain, -limit, limit);
    }
    apply(d.index, result);
}

namespace {
struct AxisEnd {
    QPointF point;
    float depth;
    int axis;
};
std::array<AxisEnd, 6> orientationEnds(const QQuaternion &worldToView) {
    std::array<AxisEnd, 6> ends;
    for (int i = 0; i < 3; ++i) {
        const auto v = worldToView.rotatedVector(axes[i]);
        for (int sign : {-1, 1})
            ends[2 * i + (sign > 0)] = {QPointF(v.z(), -v.y()) * (30 * sign), v.x() * sign, (i + 1) * sign};
    }
    std::stable_sort(ends.begin(), ends.end(), [](auto a, auto b) { return a.depth > b.depth; });
    return ends;
}
} // namespace
int orientationAxisAt(QPointF offset, const QQuaternion &worldToView) {
    const auto ends = orientationEnds(worldToView);
    for (auto it = ends.rbegin(); it != ends.rend(); ++it)
        if (norm(it->point - offset) <= 9)
            return it->axis;
    return 0;
}
void drawOrientation(QPainter &p, QPointF center, const QQuaternion &worldToView) {
    p.save();
    p.translate(center);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(160, 184, 197, 72), 1));
    p.setBrush(QColor(24, 33, 40, 215));
    p.drawEllipse(QPointF(), 42, 42);
    QFont font = p.font();
    font.setBold(true);
    font.setPixelSize(10);
    p.setFont(font);
    for (const auto &end : orientationEnds(worldToView)) {
        const int axis = std::abs(end.axis) - 1;
        const QColor ink = colors[axis];
        p.setPen(QPen(end.axis > 0 ? ink : ink.darker(165), 1.6));
        p.drawLine(QPointF(), end.point);
        p.setBrush(end.axis > 0 ? ink : QColor("#35434b"));
        p.drawEllipse(end.point, 8, 8);
        p.setPen(end.axis > 0 ? QColor("#172024") : ink);
        const QString label = (end.axis < 0 ? QStringLiteral("−") : QString()) + QStringLiteral("XYZ")[axis];
        p.drawText(QRectF(end.point - QPointF(9, 8), QSizeF(18, 16)), Qt::AlignCenter, label);
    }
    p.restore();
}
