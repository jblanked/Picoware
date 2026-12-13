#include "asset_workspace.hpp"
#include "editor_view.hpp"
#include "pie_menu.hpp"
#include "canvas_panel.hpp"
#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QMouseEvent>
#include <QAction>
#include <QMenu>
#include <QtMath>

namespace author {
struct Canvas::Pane {
    EditorCamera camera;
    EditorView renderer;
    QRect bounds;
    QQuaternion orientation;
    int kind = Perspective;
    std::optional<GizmoFrame> frame;
};
Canvas::Canvas(Workspace *workspace) : QWidget(workspace), w(*workspace) {
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(260, 240);
    setObjectName("AssetCanvas");
    gizmo.apply = [this](int, const Object &o) {
        if (!before) return;
        auto &s = w.state;
        s.doc.mesh = before->doc.mesh;
        V pivot = s.doc.pivot.value_or(s.pick.center(s.doc.mesh));
        V translation(o.position.x(), o.height, o.position.y());
        if (w.snapStep > 0)
            for (int i = 0; i < 3; i++)
                translation[i] = std::round(translation[i] / w.snapStep) * w.snapStep;
        transform(s.doc.mesh, s.pick, w.linked->isChecked(), pivot, translation, o.orientation(),
                  V(o.scale[0], o.scale[1], o.scale[2]));
        update();
    };
}
void Canvas::fit(bool selection) {
    auto &mesh = w.state.doc.mesh;
    Pick pick = w.currentPick();
    if (!selection || pick.items.isEmpty()) {
        pick = {};
        pick.all(mesh);
    }
    center = pick.center(mesh);
    double extent = 0;
    for (int k : pick.corners(mesh, false))
        extent = qMax(extent, double((mesh[k / 3].v[k % 3].p - center).length() * 2.6));
    if (extent > 0) span = qMax(.01, extent);
    if (mesh.isEmpty()) span = 3;
    imageActive = w.mode() == BillboardMode || (w.mode() == TextureMode && mesh.isEmpty());
    update();
}
void Canvas::fitActive() {
    if (!imageActive) return fit();
    zoom = 1;
    pan = {};
    update();
}
QPointF Canvas::viewAngles(int kind) const {
    switch (kind) {
    case Top:
        return {0, 90};
    case Bottom:
        return {0, -90};
    case Left:
        return {-90, 0};
    case Right:
        return {90, 0};
    case Front:
        return {0, 0};
    case Back:
        return {180, 0};
    case Isometric:
        return {45, 35.26438968};
    default:
        return {yaw, pitch};
    }
}
void Canvas::drawModel(QPainter &p, QRect area, int index, int kind, const Mesh &m, const QImage &tex) {
    if (area.width() < 2 || area.height() < 2) return;
    if (!panes[index]) panes[index] = std::make_shared<Pane>();
    auto &pane = *panes[index];
    pane.bounds = area;
    pane.frame.reset();
    auto &r = pane.renderer;
    auto &s = w.state;
    pane.kind = kind;
    auto angles = viewAngles(kind);
    auto q = QQuaternion::fromEulerAngles(-angles.y(), angles.x(), 0);
    V forward = q.rotatedVector({0, 0, -1}), right = q.rotatedVector({1, 0, 0}), up = q.rotatedVector({0, 1, 0});
    float size = span * qMax(1., double(area.height()) / area.width());
    auto &cam = pane.camera;
    cam = {center - forward * size * 1.35, right,     up,          forward, area.size(),
           kind ? size : 1.f / 1.35f,      kind != 0, size * .001f};
    auto project = [&](V pt) { return cam.project(cam.toView(pt)); };
    const auto &pick = w.currentPick();
    auto selected = pick.faces(m);
    p.save();
    p.setClipRect(area);
    p.translate(area.topLeft());
    float unit = std::pow(10., std::round(std::log10(span / 24)));
    r.beginAsset(cam, shading, w.grid->isChecked() ? unit : 0);
    QSet<int> visible;
    for (int i = 0; i < m.size(); i++) {
        if (w.mode() == ModelMode && !s.isolation.isEmpty() && !s.isolation.contains(i)) continue;
        auto &t = m[i];
        V a = t.v[0].p, b = t.v[1].p, c = t.v[2].p;
        if (w.culling->isChecked() && V::dotProduct(t.normal(), cam.orthographic ? -forward : cam.eye - a) <= 0)
            continue;
        float uv[6];
        for (int j = 0; j < 3; j++) {
            uv[j * 2] = t.v[j].uv.x();
            uv[j * 2 + 1] = t.v[j].uv.y();
        }
        visible.insert(i);
        bool mark = w.mode() == AnimationMode ? t.owner == s.part && s.part > 0
                                              : selected.contains(i) && pick.mode != Model && w.mode() != TextureMode;
        r.assetFace(i, a, b, c, uv, t.color, tex, mark);
    }
    r.finishWireframe();
    p.drawImage(0, 0, r.image());
    p.setRenderHint(QPainter::Antialiasing);
    for (int i : visible) {
        auto &t = m[i];
        if (std::any_of(std::begin(t.v), std::end(t.v),
                        [&](Corner v) { return cam.toView(v.p).z() < cam.nearDepth; }))
            continue;
        if (w.normals->isChecked()) {
            V mid = (t.v[0].p + t.v[1].p + t.v[2].p) / 3;
            p.setPen(QPen(QColor("#50e4ff"), 1.4));
            p.drawLine(project(mid), project(mid + t.normal() * size * .07));
        }
        bool chosen = selected.contains(i);
        for (int j = 0; j < 3; j++) {
            auto a = t.v[j].p, b = t.v[(j + 1) % 3].p;
            auto u = project(a), v = project(b);
            bool corner = pick.mode == Vertices || pick.mode == Edges;
            bool marked = corner ? pick.items.contains(i * 3 + j) : chosen && pick.mode != Model;
            bool front = w.xray->isChecked() ||
                         cam.toView((a + b) * .5).z() <= r.depthAt(((u + v) * .5).toPoint()) + size * .01;
            if (front && (t.wire || (marked && pick.mode != Vertices) || pick.mode == Edges)) {
                p.setPen(QPen(marked ? QColor("#ffc24a") : QColor("#446679"), marked ? 2 : 1));
                p.drawLine(u, v);
            }
            if (front && w.lengths->isChecked() && chosen) {
                p.setPen(Qt::white);
                p.drawText((u + v) * .5, QString::number((b - a).length(), 'g', 3));
            }
            if (pick.mode == Vertices &&
                (w.xray->isChecked() || cam.toView(a).z() <= r.depthAt(u.toPoint()) + size * .01)) {
                p.setPen(QColor("#152026"));
                p.setBrush(marked ? QColor("#ffc24a") : QColor("#d4edf3"));
                p.drawEllipse(u, 4, 4);
                if (marked && w.vertexInfo->isChecked()) {
                    p.setPen(Qt::white);
                    p.drawText(
                        u + QPointF(6, -6),
                        QString("(%1, %2, %3)").arg(a.x(), 0, 'g', 4).arg(a.y(), 0, 'g', 4).arg(a.z(), 0, 'g', 4));
                }
            }
        }
    }
    if (!selected.isEmpty() && w.mode() == ModelMode && w.tools->checkedId() > 0 && !w.orbit->isChecked() &&
        !w.panView->isChecked()) {
        V pivot = s.doc.pivot.value_or(pick.center(m));
        V pos = cam.toView(pivot);
        if (pos.z() >= cam.nearDepth) {
            GizmoFrame frame{cam.project(pos), {}, {}, {}, cam.unitsPerPixel(pos.z()), right, up};
            frame.viewport = QRect(QPoint(), area.size());
            frame.forward = forward;
            if (!kind) {
                frame.perspectiveDepth = pos.z();
                frame.perspectiveOffset = (frame.pivot - frame.viewport.center()) / area.height();
            }
            auto guide = [&](V axis) {
                auto v = frame.projectAxis(axis);
                double n = hypot(v.x(), v.y());
                return n < .04 ? QPointF() : v / n;
            };
            frame.x = guide({1, 0, 0});
            frame.y = guide({0, 1, 0});
            frame.z = guide({0, 0, 1});
            pane.frame = frame;
            gizmo.paint(p, frame);
        }
    }
    // The scene gizmo takes +X forward, +Z right. This camera uses -Z forward, +X right.
    pane.orientation = QQuaternion::fromAxisAndAngle(0, 1, 0, -90) * q.conjugated();
    if (gesture == Orbit && index == activePane) {
        p.setPen(QPen(QColor("#123429"), 1.5));
        p.setBrush(QColor("#63edb0"));
        p.drawEllipse(QRect(QPoint(), area.size()).center(), 4, 4);
    }
    if (w.orientation->isChecked() && (view != Quad || kind == Perspective))
        drawOrientation(p, {double(area.width() - 49), 49}, pane.orientation);
    if (view == Quad) {
        p.setPen(QColor("#b2cdd8"));
        p.drawText(12, index == 0 && w.mode() != TextureMode ? 53 : 21,
                   QStringList{"Perspective", "Orthographic", "Top", "Left", "Front"}[kind]);
    }
    if (m.isEmpty()) p.drawText(QRect(QPoint(), area.size()), Qt::AlignCenter, "Choose a primitive and click Add");
    p.restore();
}
QImage &Canvas::image() {
    auto &s = w.state;
    if (w.mode() == BillboardMode && !s.doc.sheet.frames.isEmpty())
        return s.doc.sheet.frames[s.frame * s.doc.sheet.views + s.direction];
    return s.doc.texture;
}
void Canvas::drawPixels(QPainter &p, QRect area) {
    pixels = {};
    p.save();
    p.setClipRect(area);
    imageArea = area;
    const bool uvOnly = w.mode() == TextureMode && w.state.doc.mapped && image().isNull();
    if ((w.mode() == BillboardMode && w.state.doc.sheet.frames.isEmpty()) || (!uvOnly && image().isNull())) {
        p.setPen(Qt::white);
        p.drawText(area.adjusted(6, 0, -6, 0), Qt::AlignCenter | Qt::TextWordWrap,
                   w.mode() == BillboardMode ? "New Billboard or Bake from Model" : "New Texture or Import image…");
        p.restore();
        return;
    }
    const QSize img = uvOnly ? w.textureSize->currentData().toSize() : image().size();
    double scale = zoom * qMax(.1, qMin((area.width() - 32.) / img.width(), (area.height() - 32.) / img.height()));
    pixels = QRectF(QPointF(), QSizeF(img) * scale);
    pixels.moveCenter(area.center() + pan);
    auto point = [&](double x, double y) { return pixels.topLeft() + QPointF(x, y) * scale; };
    p.fillRect(pixels, QColor("#5d6b73"));
    for (int y = 0; y < img.height(); y++)
        for (int x = y % 2; x < img.width(); x += 2)
            p.fillRect(QRectF(point(x, y), point(x + 1, y + 1)), QColor("#48575e"));
    if (!uvOnly) p.drawImage(pixels, image());
    if (w.grid->isChecked() && scale >= 6) {
        p.setPen(QColor(0, 0, 0, 65));
        for (int x = 0; x <= img.width(); x++)
            p.drawLine(point(x, 0), point(x, img.height()));
        for (int y = 0; y <= img.height(); y++)
            p.drawLine(point(0, y), point(img.width(), y));
    }
    if (w.mode() == TextureMode && w.uvOverlay->isChecked()) {
        auto &m = w.state.doc.mesh;
        auto ids = w.currentPick().faces(m);
        for (int pass = 0; pass < 2; pass++) {
            p.setPen(QPen(pass ? QColor("#ffb833") : QColor(50, 173, 226, 150), pass ? 2 : 1));
            for (int i = 0; i < m.size(); i++)
                if (ids.contains(i) == bool(pass)) {
                    QPolygonF polygon;
                    for (auto &v : m[i].v)
                        polygon << point(v.uv.x() * img.width(), v.uv.y() * img.height());
                    p.drawPolygon(polygon);
                }
        }
    }
    p.restore();
}
void Canvas::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), QColor("#30383c"));
    for (auto &pane : panes)
        if (pane) pane->bounds = {};
    pixels = {};
    imageArea = {};
    QRect area = rect();
    const bool imageMode = w.mode() == TextureMode || w.mode() == BillboardMode;
    if (imageMode || view == Quad) {
        // Keep image pixels and all four cameras inside the unobstructed area.
        for (auto *panel : {w.toolsPanel, w.inspector}) {
            if (!panel->isExpandedOverlay()) continue;
            QRect bounds(mapFromGlobal(panel->mapToGlobal(QPoint())), panel->size());
            if (bounds.left() < 20 && bounds.right() < width() / 2) area.setLeft(bounds.right() + 1);
            if (bounds.right() > width() - 20 && bounds.left() > width() / 2) area.setRight(bounds.left() - 1);
        }
        area.adjust(0, 38, 0, -56);
    }
    if (imageMode) {
        if (w.mode() == BillboardMode || w.state.doc.mesh.isEmpty()) {
            drawPixels(p, area);
            return;
        }
        int split = area.center().x();
        drawPixels(p, QRect(area.topLeft(), QPoint(split, area.bottom())));
        area.setLeft(split + 2);
    }
    auto &doc = w.state.doc;
    auto m = w.mode() == AnimationMode ? doc.posed(w.state.pose) : doc.mesh;
    QImage tex = doc.texture.convertToFormat(QImage::Format_RGB16);
    if (view == Quad) {
        for (int i = 0; i < 4; i++) {
            int x = area.width() / 2, y = area.height() / 2;
            drawModel(p, QRect(area.left() + i % 2 * x, area.top() + i / 2 * y, x - 1, y - 1), i, (i + 2) % 5, m,
                      tex);
        }
    } else
        drawModel(p, area, 0, view, m, tex);
}
QPoint Canvas::pixel(QPointF p) {
    auto offset = p - pixels.topLeft();
    auto &img = image();
    return {qFloor(offset.x() * img.width() / pixels.width()), qFloor(offset.y() * img.height() / pixels.height())};
}
void Canvas::stroke(QPoint pt, bool erase) {
    auto &img = image();
    if (!img.valid(pt)) return;
    auto mode = w.paintTool();
    bool mask = w.mode() == BillboardMode;
    QRgb c = mask ? unpack332(pack332(w.ink)) : unpack565(pack565(w.ink));
    if (erase || mode == "Eraser") c = mask ? 0 : qRgb(255, 255, 255);
    if (mode == "Picker" && !erase) {
        w.chooseColor(img.pixel(pt));
        return;
    }
    if (mode == "Fill" && !erase) {
        auto old = img.pixel(pt);
        if (old == c) return;
        QList<QPoint> todo{pt};
        while (!todo.isEmpty()) {
            auto p = todo.takeLast();
            if (!img.valid(p) || img.pixel(p) != old) continue;
            img.setPixel(p, c);
            for (auto delta : {QPoint(1, 0), QPoint(-1, 0), QPoint(0, 1), QPoint(0, -1)})
                todo << p + delta;
        }
    } else {
        bool shape = !erase && (mode == "Line" || mode == "Rectangle");
        if (shape)
            img = mask ? before->doc.sheet.frames[w.state.frame * w.state.doc.sheet.views + w.state.direction]
                       : before->doc.texture;
        QPainter p(&img);
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.setPen(QPen(QColor::fromRgba(c), mode == "Brush" ? w.brushSize->value() : 1, Qt::SolidLine, Qt::SquareCap));
        if (shape && mode == "Rectangle")
            p.drawRect(QRect(firstPixel, pt).normalized().adjusted(0, 0, -1, -1));
        else
            p.drawLine(shape ? firstPixel : previous, pt);
    }
    previous = pt;
    update();
}
void Canvas::mousePressEvent(QMouseEvent *e) {
    if (gesture != Idle) return;
    setFocus();
    start = previous = e->pos();
    lastPosition = e->position();
    dragButton = e->button();
    snapAxis = 0;
    // A zoomed texture can extend beyond its pane. Keep the 3D half pickable.
    if (imageArea.contains(start)) {
        imageActive = !w.orbit->isChecked();
        if (e->button() == Qt::MiddleButton || (e->button() == Qt::LeftButton && w.panView->isChecked())) {
            setCursor(Qt::ClosedHandCursor);
            gesture = PanImage;
            return;
        }
        if (!pixels.contains(start) || (dragButton == Qt::LeftButton && w.orbit->isChecked())) return;
        if (image().isNull()) {
            w.message("UV map only. Choose New Texture or Import image… to paint.");
            return;
        }
        w.playback.stop();
        w.updateUi();
        firstPixel = previous = pixel(start);
        if (w.paintTool() == "Picker" && e->button() == Qt::LeftButton) {
            stroke(firstPixel, false);
            return;
        }
        before = w.state;
        gesture = Paint;
        stroke(firstPixel, e->button() == Qt::RightButton);
        return;
    }
    for (int i = 0; i < 4; i++)
        if (panes[i] && panes[i]->bounds.contains(start)) {
            imageActive = false;
            activePane = i;
            auto &pane = *panes[i];
            auto local = start - pane.bounds.topLeft();
            const bool free = view != Quad || pane.kind == Perspective;
            const auto offset = local - QPoint(pane.bounds.width() - 49, 49);
            bool compass = free && w.orientation->isChecked() && QPointF::dotProduct(offset, offset) <= 42 * 42;
            if (dragButton == Qt::RightButton || (dragButton == Qt::LeftButton && compass)) {
                // A click opens the wheel or snaps to an axis. A drag must not do either.
                if (dragButton == Qt::LeftButton) snapAxis = orientationAxisAt(offset, pane.orientation);
                gesture = PendingOrbit;
                return;
            }
            if (dragButton == Qt::MiddleButton ||
                (dragButton == Qt::LeftButton && (w.orbit->isChecked() || w.panView->isChecked()))) {
                const bool middle = dragButton == Qt::MiddleButton;
                if (middle && e->modifiers().testFlags(Qt::ShiftModifier | Qt::ControlModifier)) {
                    gesture = Zoom;
                    zoomAnchor = anchorAt(i, e->position());
                } else {
                    const bool orbit = middle ? e->modifiers().testFlag(Qt::ShiftModifier) : w.orbit->isChecked();
                    if (orbit && !free) activePane = 3;
                    gesture = orbit ? Orbit : Pan;
                }
                setCursor(gesture == Zoom ? Qt::SizeVerCursor : Qt::ClosedHandCursor);
                update();
                return;
            }
            if (dragButton != Qt::LeftButton) return;
            if (pane.frame && gizmo.press(*pane.frame, 0, Object{}, local)) {
                gesture = Handle;
                before = w.state;
                return;
            }
            auto &s = w.state;
            auto &m = s.doc.mesh;
            auto &cam = pane.camera;
            auto &pick = w.currentPick();
            int face = pane.renderer.pick(local), corner = 0;
            if (pick.mode >= Edges) {
                face = -1;
                float best = 12;
                for (int k = 0; k < m.size() * 3; k++) {
                    if (w.mode() == ModelMode && !s.isolation.isEmpty() && !s.isolation.contains(k / 3)) continue;
                    V a = cam.toView(m[k / 3].v[k % 3].p), b = cam.toView(m[k / 3].v[(k + 1) % 3].p);
                    if (a.z() < cam.nearDepth || b.z() < cam.nearDepth) continue;
                    QPointF u = cam.project(a), ab = cam.project(b) - u;
                    double t =
                        pick.mode == Vertices
                            ? 0
                            : qBound(0., QPointF::dotProduct(local - u, ab) / qMax(1e-8, QPointF::dotProduct(ab, ab)),
                                     1.);
                    auto p = u + t * ab;
                    float dist = QLineF(p, local).length();
                    if (dist >= best) continue;
                    float z = cam.orthographic ? a.z() * (1 - t) + b.z() * t : 1 / ((1 - t) / a.z() + t / b.z());
                    if (!w.xray->isChecked() && z > pane.renderer.depthAt(p.toPoint()) + span * .01) continue;
                    best = dist;
                    face = k / 3;
                    corner = k % 3;
                }
            }
            pick.select(m, face, corner, e->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier));
            w.updateUi();
            return;
        }
}
V Canvas::anchorAt(int i, QPointF position) const {
    const auto &pane = *panes[i];
    const auto &cam = pane.camera;
    auto local = position - pane.bounds.topLeft();
    float depth = pane.renderer.depthAt(local.toPoint());
    if (!std::isfinite(depth)) depth = cam.toView(center).z();
    return cam.eye + cam.offsetAt(local, depth);
}
void Canvas::zoomAt(double factor, V anchor) {
    double old = span;
    span = qBound(.0001, span * factor, 1e7);
    center += (anchor - center) * (1 - span / old);
    update();
}
void Canvas::navigate(QPointF position) {
    auto delta = position - lastPosition;
    if (delta.isNull()) return;
    if (gesture == PendingOrbit) {
        if (delta.manhattanLength() < QApplication::startDragDistance()) return;
        if (view == Quad) activePane = 3;
        gesture = Orbit;
        setCursor(Qt::ClosedHandCursor);
    }
    if (gesture == Orbit) {
        // Leave an aligned single view at its current angle. The three
        // drafting views in Quad stay aligned while the fourth rotates.
        if (view != Quad && view != Perspective && view != Orthographic) {
            auto angles = viewAngles(view);
            yaw = angles.x();
            pitch = angles.y();
            w.camera->setCurrentIndex(Orthographic);
        }
        // Scene heading and pitch describe the look direction. The asset
        // stores the inverse rotation of the camera around its target.
        yaw = std::remainder(yaw + delta.x() * .3, 360.);
        pitch = qBound(-90., pitch - delta.y() * .3, 90.);
    } else if (gesture == Pan) {
        const auto &c = panes[activePane]->camera;
        center += (c.up * delta.y() - c.right * delta.x()) * c.unitsPerPixel(c.toView(center).z());
    } else if (gesture == PanImage)
        pan += delta;
    else if (gesture == Zoom)
        zoomAt(std::exp(qBound(-2., delta.y() * .012, 2.)), zoomAnchor);
    lastPosition = position;
    update();
}
void Canvas::mouseMoveEvent(QMouseEvent *e) {
    if (gesture == Idle) return;
    if (gesture == Paint) {
        if (!imageArea.contains(e->pos()) || pixels.isEmpty()) return;
        stroke(pixel(e->position()), dragButton == Qt::RightButton);
    } else if (gesture == Handle)
        gizmo.move(e->pos() - panes[activePane]->bounds.topLeft());
    else
        navigate(e->position());
}
void Canvas::stopGesture() {
    gesture = Idle;
    dragButton = Qt::NoButton;
    unsetCursor();
    update();
}
void Canvas::mouseDoubleClickEvent(QMouseEvent *e) {
    if (e->button() == Qt::MiddleButton && !before) {
        stopGesture();
        imageActive = imageArea.contains(e->pos());
        fitActive();
    } else
        QWidget::mouseDoubleClickEvent(e);
}
void Canvas::mouseReleaseEvent(QMouseEvent *e) {
    if (gesture == Idle || dragButton != e->button()) return;
    if (gesture != Paint && gesture != Handle) navigate(e->position());
    const bool click = gesture == PendingOrbit;
    gizmo.release();
    stopGesture();
    if (before) {
        w.record(*before);
        before.reset();
    }
    if (click && e->button() == Qt::RightButton && w.mode() == ModelMode)
        pie(e->globalPosition().toPoint());
    else if (click && snapAxis) {
        auto angles = viewAngles(snapAxis == 1    ? Right
                                 : snapAxis == -1 ? Left
                                 : snapAxis == 2  ? Top
                                 : snapAxis == -2 ? Bottom
                                 : snapAxis == 3  ? Front
                                                  : Back);
        yaw = angles.x();
        pitch = angles.y();
        if (view != Quad) w.camera->setCurrentIndex(Orthographic);
    }
}
void Canvas::wheelEvent(QWheelEvent *e) {
    if (gesture != Idle) return;
    const double steps = e->pixelDelta().y() ? e->pixelDelta().y() / 100. : e->angleDelta().y() / 120.;
    if (!steps) return;
    if (w.mode() == BillboardMode || (w.mode() == TextureMode && imageArea.contains(e->position().toPoint()))) {
        imageActive = true;
        const double old = zoom;
        zoomBy(std::pow(.8, qBound(-8., steps, 8.)), true);
        pan += (e->position() - pixels.center()) * (1 - zoom / old);
        return;
    }
    for (int i = 0; i < 4; i++)
        if (panes[i] && panes[i]->bounds.contains(e->position().toPoint())) {
            imageActive = false;
            zoomAt(std::pow(1.25, qBound(-8., steps, 8.)), anchorAt(i, e->position()));
            return;
        }
}
void Canvas::zoomBy(double factor, bool image) {
    if (image) {
        zoom = qBound(.25, zoom * factor, 32.);
        update();
    } else
        zoomAt(1 / factor, center);
}
void Canvas::keyPressEvent(QKeyEvent *e) {
    if (e->key() == Qt::Key_F && !e->modifiers()) {
        if (w.mode() == BillboardMode || w.state.doc.mesh.isEmpty())
            fitActive();
        else
            fit(true);
        return;
    }
    if (w.mode() != ModelMode) {
        QWidget::keyPressEvent(e);
        return;
    }
    if (e->matches(QKeySequence::SelectAll)) {
        w.state.pick.all(w.state.doc.mesh);
        w.updateUi();
    } else if (e->key() == Qt::Key_Delete)
        w.useTool("Delete");
    else
        QWidget::keyPressEvent(e);
}
void Canvas::pie(QPoint point) {
    using C = PieCommand;
    QMenu menu;
    QHash<C, QAction *> actions;
    for (int i = 0; i < 3; i++)
        actions[C(i)] =
            menu.addAction(w.tools->button(i + 1)->text(), w.tools->button(i + 1), &QAbstractButton::click);
    actions[C::Duplicate] = menu.addAction("Duplicate", this, [this] { w.useTool("Duplicate"); });
    actions[C::Remove] = menu.addAction("Remove", this, [this] { w.useTool("Delete"); });
    actions[C::Frame] = menu.addAction("Frame", this, [this] { fit(true); });
    actions[C::Quad] =
        menu.addAction("Quad View", this, [this] { w.camera->setCurrentIndex(view == Quad ? Perspective : Quad); });
    actions[C::Select] = menu.addAction("Select all", this, [this] {
        w.state.pick.all(w.state.doc.mesh);
        w.updateUi();
    });
    showPieMenu(this, point, PieContext::Asset, actions);
}
} // namespace author
