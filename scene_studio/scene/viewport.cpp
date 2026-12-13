#include "asset_document.hpp"
#include "gameplay.hpp"
#include "play_collision.hpp"
#include "viewport.hpp"
#include "pickup_sound.hpp"
#include <QApplication>
#include <QContextMenuEvent>
#include <QVector3D>
#include <QWheelEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QtMath>
#include <algorithm>
#include <limits>

LayoutView::LayoutView(const Scene &s, const Library &lib) : scene(s), library(lib) {
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(250, 250);
    setCursor(Qt::OpenHandCursor);
}
QTransform LayoutView::grid() const {
    QTransform t;
    t.translate(width() / 2., height() / 2.);
    const double unit = std::min(width(), height()) / (2. * worldRadius + 2);
    t.scale(unit * zoom, unit * zoom);
    return t.translate(-center.x(), -center.y());
}
static QPainterPath localFootprint(const Asset &asset, const pico_studio::v3::Tilt &tilt) {
    QPainterPath path;
    if (!asset.billboard.isEmpty()) {
        const double radius = asset.worldHeight / 2;
        path.addEllipse(QPointF(), radius, radius);
        return path;
    }
    path.setFillRule(Qt::WindingFill);
    for (const auto &f : asset.faces) {
        QPolygonF tri;
        for (int k : {0, 3, 6}) {
            const Vector point = tilt.vertex(f.v + k);
            tri << QPointF(point.x, point.z);
        }
        // Give every projected triangle the same winding for the union.
        const auto a = tri[1] - tri[0], b = tri[2] - tri[0];
        if (a.x() * b.y() - a.y() * b.x() < 0)
            std::swap(tri[1], tri[2]);
        path.addPolygon(tri);
        path.closeSubpath();
    }
    return path.simplified();
}
QPainterPath LayoutView::footprint(const Object &obj) const {
    QTransform placement;
    placement.translate(obj.position.x(), obj.position.y());
    placement.rotate(obj.angle);

    const Asset &asset = library.constFind(obj.asset).value();
    if (obj.terrain) {
        const auto &t=*obj.terrain;
        QPainterPath bounds;
        bounds.addRect(-t.width*.5,-t.depth*.5,t.width,t.depth);
        placement.scale(obj.scale[0],obj.scale[2]);
        return placement.map(bounds);
    }
    OutlineKey key{obj.asset, obj.rotationX, obj.rotationZ, obj.scale};
    // Upright instances share one outline even when their lot dimensions differ.
    // Tilted meshes must be scaled in 3D before projection onto the map.
    if (!asset.billboard.isEmpty() || (key.pitch == 0 && key.roll == 0)) {
        placement.scale(obj.scale[0], obj.scale[2]);
        key = {obj.asset, 0, 0, {1, 1, 1}};
    }

    auto *outline = outlines.object(key);
    if (!outline) {
        const Vector scale(key.scale[0], key.scale[1], key.scale[2]);
        outline = new QPainterPath(localFootprint(asset, {float(key.pitch), float(key.roll), scale}));
        outlines.insert(key, outline);
    }
    return placement.map(*outline);
}
static void marker(QPainter &p, QPointF pos, double angle, QColor color) {
    p.save();
    p.translate(pos);
    p.rotate(angle);
    p.setBrush(color);
    p.setPen(Qt::NoPen);
    p.drawPolygon(QPolygonF{{10, 0}, {-6, -6}, {-3, 0}, {-6, 6}});
    p.restore();
}
GizmoFrame LayoutView::gizmoFrame() const {
    const auto t = grid();
    if (selected==-1) {
        GizmoFrame frame{t.map(scene.spawn), {1,0}, {}, {0,1}, 1./t.m11()};
        frame.yawOnly=true;
        frame.startHeading=scene.heading;
        return frame;
    }
    const Object &obj = scene.objects[selected];
    GizmoFrame frame{t.map(obj.position), {1, 0}, {}, {0, 1}, 1. / t.m11()};
    frame.scaleOrientation = obj.orientation();
    frame.yawOnly = obj.terrain || !library.constFind(obj.asset)->billboard.isEmpty();
    return frame;
}
const EditorView &LayoutView::renderSurface(const QTransform &transform) const {
    const QColor ink = palette().text().color();
    if (!surface.dirty && surface.transform == transform && surface.renderer.image().size() == size() &&
        surface.selection == selectedObjects && surface.ink == ink)
        return surface.renderer;

    // Looking straight down, world X goes right and Z goes down, exactly as in grid().
    const EditorCamera camera{{float(center.x()), 0, float(center.y())}, {1,0,0}, {0,0,-1}, {0,-1,0},
                              size(), float(height()/transform.m11()), true, std::numeric_limits<float>::lowest()};
    surface.renderer.beginLayout(camera, shading.value_or(ViewportShading::Textured));
    const QRectF visible = transform.inverted().mapRect(rect());
    for (int i = 0; i < scene.objects.size(); ++i) {
        const auto &object = scene.objects[i];
        if (object.editor->hidden || (!shading && !object.terrain)) continue;
        const auto &asset = library.constFind(object.asset).value();
        if (!asset.billboard.isEmpty()) continue;
        // Edge-on surfaces can have an empty footprint but still contribute wire edges.
        const QRectF bounds = footprint(object).controlPointRect();
        if (bounds.isEmpty() || visible.intersects(bounds))
            surface.renderer.layoutMesh(i, object, asset, selectedObjects.contains(i));
    }
    surface.renderer.finishWireframe(ink);
    surface.selection = selectedObjects;
    surface.transform = transform;
    surface.ink = ink;
    surface.dirty = false;
    return surface.renderer;
}

void LayoutView::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), palette().base());
    p.setRenderHint(QPainter::Antialiasing);
    const auto t = grid();
    const QRectF visible = t.inverted().mapRect(rect());
    const int step = t.m11() >= 5 ? 1 : (t.m11() >= 1 ? 7 : roadSpacing);
    auto gridLines = [&](int spacing, QColor color) {
        p.setPen(color);
        for (int i = -worldRadius; i <= worldRadius; i += spacing) {
            if (i >= visible.left() && i <= visible.right())
                p.drawLine(t.map(QPointF(i, -worldRadius)), t.map(QPointF(i, worldRadius)));
            if (i >= visible.top() && i <= visible.bottom())
                p.drawLine(t.map(QPointF(-worldRadius, i)), t.map(QPointF(worldRadius, i)));
        }
    };
    if (!shading && scene.hasTerrain()) p.drawImage(QPoint(),renderSurface(t).image());
    if (gridVisible) {
        gridLines(step, palette().button().color());
        gridLines(roadSpacing, palette().mid().color());
    }
    if (shading) p.drawImage(QPoint(), renderSurface(t).image());
    for (int i = 0; i < scene.objects.size(); ++i) {
        const auto &obj = scene.objects[i];
        if (obj.editor->hidden) continue;
        const bool active = selectedObjects.contains(i);
        p.setPen(QPen(active ? QColor("#ffe29b") : QColor("#91b5ac"), active ? 2 : 1));
        p.setBrush(active ? QColor("#917850") : QColor("#537c73"));
        const Asset &asset = library.constFind(obj.asset).value();
        if (!shading || !asset.billboard.isEmpty()) {
            if (obj.terrain || shading == ViewportShading::Wireframe) p.setBrush(Qt::NoBrush);
            p.drawPath(t.map(footprint(obj)));
        }
        p.drawEllipse(t.map(obj.position), 2, 2);
        if (obj.placement && obj.placement->kind == pico_studio::GridKind::Road) {
            QPolygonF centerline;
            for (int step = 0; step <= 20; ++step) {
                pico_studio::RoadSample sample;
                pico_studio::sampleRoad(*obj.placement, step / 20.f, 0, sample);
                centerline << t.map(QPointF(sample.x, sample.z));
            }
            p.setPen(QPen(active ? QColor("#ffe29b") : QColor("#bdccba"), 1, Qt::DashLine));
            p.drawPolyline(centerline);
        }
        if (active && !asset.billboard.isEmpty()) {
            const double yaw = qDegreesToRadians(obj.angle + asset.viewZeroDegrees);
            const QPointF origin = t.map(obj.position);
            p.drawLine(origin, origin + QPointF(std::cos(yaw), std::sin(yaw)) * 16);
        }
    }
    const auto spawn = t.map(scene.spawn);
    if (selected == -1) {
        if (showHandles() && gizmo.currentTool()==TransformTool::Rotate)
            gizmo.paint(p,gizmoFrame());
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor("#ffe29b"), 2));
        p.drawEllipse(spawn, 12, 12);
    }
    marker(p, spawn, scene.heading, QColor("#f5c879"));
    if (QLineF(eye, scene.spawn).length() > 0.01 || std::abs(heading - scene.heading) > 0.01)
        marker(p, t.map(eye), heading, QColor("#84e4cf"));
    if (showHandles() && selected >= 0 && selected < scene.objects.size() && !scene.objects[selected].placement)
        gizmo.paint(p, gizmoFrame());
    if (terrainCursor) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor("#ffda72"),2));
        double r=terrainCursor->radius*t.m11();
        p.drawEllipse(t.map(terrainCursor->center),r,r);
    }
    drawSelectionRegion(p);
}
void LayoutView::fit() {
    gizmo.release();
    center = {};
    zoom = 1;
    update();
}
void LayoutView::frameContents() {
    QRectF bounds(scene.spawn - QPointF(1,1), QSizeF(2,2));
    for (const Object &object : scene.objects)
        if (!object.editor->hidden) bounds |= footprint(object).boundingRect();
    frameBounds(bounds, 32.);
}
void LayoutView::frameSelection() {
    frameItems(selected == -1 ? QSet<int>{-1} : selectedObjects);
}
void LayoutView::frameItems(const QSet<int> &items) {
    if (items.isEmpty()) return;
    if (items.contains(-1)) {
        frameBounds(QRectF(scene.spawn, QSizeF(0, 0)), 8.);
        return;
    }
    QRectF bounds;
    for (int index : items) {
        const auto &obj = scene.objects[index];
        const QRectF marker(obj.position - QPointF(.1, .1), QSizeF(.2, .2));
        bounds |= marker.united(footprint(obj).boundingRect());
    }
    frameBounds(bounds, 8.);
}
void LayoutView::frameBounds(const QRectF &bounds, double minimumSpan) {
    gizmo.release();
    center = bounds.center();
    const double span = std::max({minimumSpan, bounds.width()*1.1, bounds.height()*1.1});
    zoom = std::clamp((2.*worldRadius+2)/span, 0.25, 384.);
    update();
}
void LayoutView::wheelEvent(QWheelEvent *e) {
    if (gizmo.active() || drag || panButton != Qt::NoButton)
        return;
    const double steps =
        e->pixelDelta().y() ? e->pixelDelta().y() / 100. : e->angleDelta().y() / 120.;
    zoomAt(std::pow(1.25, steps), e->position());
    e->accept();
}
void LayoutView::zoomBy(double factor) {
    zoomAt(factor, QRectF(rect()).center());
}
void LayoutView::zoomAt(double factor, QPointF pixel) {
    const auto anchor = grid().inverted().map(pixel);
    zoom = std::clamp(zoom * factor, 0.25, 384.);
    center += anchor - grid().inverted().map(pixel);
    update();
}
std::optional<QVector3D> LayoutView::placementAt(QPointF pixel) const {
    const auto p = grid().inverted().map(pixel);
    if (std::abs(p.x()) > worldRadius || std::abs(p.y()) > worldRadius) return {};
    return QVector3D(p.x(), scene.ground(p), p.y());
}
void LayoutView::cancelDrag() {
    cancelRegion();
    gizmo.release();
    drag.reset();
    panButton = Qt::NoButton;
    setCursor(Qt::OpenHandCursor);
}
int LayoutView::hitAt(QPointF pixel) const {
    const auto t = grid();
    if (QLineF(pixel, t.map(scene.spawn)).length() <= 12)
        return -1;
    const auto pos = t.inverted().map(pixel);
    // Billboard markers overlay the mesh image. A mesh origin is a fallback
    // for small or edge-on props, never a reason to pick through a visible face.
    int origin = -2;
    for (int i = scene.objects.size() - 1; i >= 0; --i) {
        const auto &obj = scene.objects[i];
        if (!obj.selectable() || (!shading && obj.terrain)) continue;
        const bool near = QLineF(pixel, t.map(obj.position)).length() <= 7;
        if (!shading || !library.constFind(obj.asset)->billboard.isEmpty()) {
            if (near || footprint(obj).contains(pos)) return i;
        } else if (near && origin == -2) origin = i;
    }
    if (shading || scene.hasTerrain()) {
        const int mesh = renderSurface(t).pick({qFloor(pixel.x()), qFloor(pixel.y())});
        if (mesh >= 0) return scene.objects[mesh].selectable() ? mesh : -2;
    }
    return origin;
}
QSet<int> LayoutView::objectsInRegion(const QPainterPath &path) const {
    const auto world = grid().inverted().map(path);
    QSet<int> hits;
    for (int i = 0; i < scene.objects.size(); ++i) {
        const Object &obj = scene.objects[i];
        if (obj.selectable() && (world.contains(obj.position) || world.intersects(footprint(obj))))
            hits.insert(i);
    }
    return hits;
}
void LayoutView::contextMenuEvent(QContextMenuEvent *e) {
    const int hit = e->reason() == QContextMenuEvent::Keyboard ? selected : hitAt(e->pos());
    if (assetMenu)
        assetMenu(hit, e->globalPos());
}
void LayoutView::mousePressEvent(QMouseEvent *e) {
    if (gizmo.active() || drag || panButton != Qt::NoButton ||
        (e->button() != Qt::LeftButton && e->button() != Qt::MiddleButton))
        return;
    if (e->button() == Qt::LeftButton && !e->modifiers().testFlag(Qt::ControlModifier) && selected >= 0 && !scene.objects[selected].placement &&
        gizmo.press(gizmoFrame(), selected, scene.objects[selected], e->position())) {
        setCursor(Qt::ClosedHandCursor);
        return;
    }
    const auto pos = grid().inverted().map(e->position());
    const int hit = hitAt(e->position());
    if (e->button()==Qt::LeftButton && gizmo.currentTool()==TransformTool::Rotate) {
        if (hit==-1) select(-1);
        if (selected==-1 && gizmo.pressStart(gizmoFrame(),e->position())) {
            setCursor(Qt::ClosedHandCursor);
            return;
        }
    }
    if (e->button() == Qt::MiddleButton || hit == -2) {
        panButton = e->button();
        grabOffset = pos;
        setCursor(Qt::ClosedHandCursor);
        return;
    }
    select(hit);
    if (hit >= 0 && scene.objects[hit].placement) return;
    drag = Drag{e->position(), hit < 0 ? scene.spawn : scene.objects[hit].position,
                hit >= 0 && e->modifiers().testFlag(Qt::ControlModifier)};
    setCursor(Qt::ClosedHandCursor);
}
void LayoutView::dragTo(QPointF pixel) {
    if (!drag) return;
    const auto delta = pixel - drag->press;
    if (drag->copy) {
        if (delta.manhattanLength() < QApplication::startDragDistance()) return;
        drag->copy = false;
        if (!duplicate || duplicate() < 0) { cancelDrag(); return; }
    }
    const auto pos = drag->start + delta / grid().m11();
    move({std::clamp(pos.x(), -double(worldRadius), double(worldRadius)),
          std::clamp(pos.y(), -double(worldRadius), double(worldRadius))});
}
void LayoutView::mouseMoveEvent(QMouseEvent *e) {
    if (gizmo.active()) gizmo.move(e->position());
    else if (panButton != Qt::NoButton) {
        center += grabOffset - grid().inverted().map(e->position());
        update();
    } else if (e->buttons().testFlag(Qt::LeftButton)) dragTo(e->position());
}
void LayoutView::mouseReleaseEvent(QMouseEvent *e) {
    if (panButton != Qt::NoButton) {
        if (e->button() != panButton) return;
        center += grabOffset - grid().inverted().map(e->position());
        update();
    } else if (e->button() != Qt::LeftButton) return;
    else if (gizmo.active()) gizmo.move(e->position());
    else dragTo(e->position());
    cancelDrag();
}

Preview::Preview(const Scene &s, const Library &lib, Pane type) : pane(type), library(lib), scene(s) {
    setMinimumSize(160, 128);
    setFocusPolicy(Qt::StrongFocus);
    clock.setInterval(33);
    connect(&clock, &QTimer::timeout, this, [this] { step(); });
}
void Preview::syncFixedPane() {
    if (!isHidden()) {
        rebuild(scene);
        if (needsFrame)
            frameScene();
    } else {
        endDrag();
        game.reset();
        billboardData.clear();
    }
}

const Scene &Preview::visibleScene() const {
    return visiting() ? world.rooms.constFind(currentRoom).value() : scene;
}
void Preview::rebuild(const Scene &) { buildLevel(visibleScene()); }

void Preview::buildLevel(const Scene &s) {
    cancelRegion();
    endDrag();
    if (pane != Pane::Free && isHidden())
        return;
    game = std::make_unique<Game>("Preview", Vector(2*worldRadius, 2*worldRadius), &draw);
    auto *level = new EditorView("Scene", Vector(2 * worldRadius, 2 * worldRadius), game.get());
    game->level_add(level);
    level->setClearAllowed(false);
    billboardData.clear();
    eventObjects.clear();
    for (int i = 0; i < s.objects.size(); ++i) {
        const auto &obj = s.objects[i];
        if (!obj.event.trigger.isEmpty()) eventObjects.append(i);
        const Asset &asset = library.constFind(obj.asset).value();
        if (!addSceneObject(*level, obj, asset)) continue;
        if (!asset.billboard.isEmpty()) billboardData.insert(i, asset.billboard);
        else applyMaterial(*level->getEntity(level->getEntityCount()-1)->sprite_3d, asset);
    }
    game->start();
    if (isPlaying()) restoreHidden();
    else syncVisibility();
    render();
}
QQuaternion Preview::viewRotation() const {
    // In the engine's level camera space +X is forward and +Z is right.
    return QQuaternion::fromAxisAndAngle(0, 0, 1, -camera.pitch) *
           QQuaternion::fromAxisAndAngle(0, 1, 0, camera.heading);
}
void Preview::syncObject(int index, const Object &obj) {
    auto *entity = game->current_level->getEntity(index);
    const Asset &asset = library.constFind(obj.asset).value();
    if (!asset.billboard.isEmpty()) {
        auto *billboard = static_cast<pico_studio::SceneBillboard *>(entity);
        billboard->place(obj.position.x(), obj.position.y(), obj.height, obj.angle, 1, obj.axisScale());
        return;
    }
    const auto faces = obj.terrain ? obj.terrain->faces() : asset.faces;
    const pico_studio::v3::Tilt tilt(obj.rotationX, obj.rotationZ, obj.axisScale());
    for (int i = 0; i < faces.size(); ++i) {
        const auto &face = faces[i];
        const Vector v[] = {tilt.vertex(face.v), tilt.vertex(face.v+3), tilt.vertex(face.v+6)};
        entity->sprite_3d->updateTriangle(i, v[0].x, v[0].y, v[0].z,
            v[1].x, v[1].y, v[1].z, v[2].x, v[2].y, v[2].z, face.color, false);
    }
    pico_studio::v3::setTransform(*entity, obj.position.x(), obj.position.y(), obj.angle, 1,
                                  obj.height);
}
void Preview::syncVisibility() {
    if (!game || isPlaying()) return;
    auto *level = editorLevel();
    level->hiddenObjects.clear();
    for (int i = 0; i < scene.objects.size(); ++i)
        if (scene.objects[i].editor->hidden) level->hiddenObjects.insert(i);
    level->invalidateShadows();
}
void Preview::updateObjects(const QSet<int> &indices) {
    if (!game || visiting())
        return;
    editorLevel()->invalidateShadows();
    for (int index : indices) syncObject(index, scene.objects[index]);
    render();
}
void Preview::resetNavigation() {
    endDrag();
    keys.clear();
    liftY.reset();
    orbitMouse.reset();
    lookPress.reset();
    looking = false;
    if (pane == Pane::Free) {
        elapsed.start();
        clock.start();
        setFocus();
    }
}
void Preview::resetScene() {
    mode = Editing;
    world={}; currentRoom.clear();
    switch (pane) {
    case Pane::Top:
        camera = {{}, -90., 0., -90.};
        break;
    case Pane::Left:
        camera = {{}, 0., 0., 0.};
        break;
    case Pane::Front:
        camera = {{}, -90., 0., 0.};
        break;
    case Pane::Free:
        camera = {{}, 40., 0., -30.};
        break;
    }
    needsFrame = true;
    rebuild(scene);
    frameScene();
}
EditorView *Preview::editorLevel() const { return static_cast<EditorView *>(game->current_level); }
EditorCamera Preview::viewCamera() const {
    const bool parallel = !isPlaying() && orthographic;
    const auto inverse = viewRotation().conjugated();
    // A one-unit vertical span at depth one gives a 53 degree perspective field of view.
    return {{float(camera.eye.x()), float(camera.height), float(camera.eye.y())},
            inverse.rotatedVector({0, 0, 1}),
            inverse.rotatedVector({0, 1, 0}),
            inverse.rotatedVector({1, 0, 0}),
            imageRect().size(),
            float(parallel ? orbitDistance : 1.),
            parallel,
            pane == Pane::Free ? .05f : std::numeric_limits<float>::lowest()};
}
QVector3D Preview::orbitPivot() const {
    const auto view = viewCamera();
    return view.eye + view.forward * orbitDistance;
}
void Preview::setEye(QVector3D eye) {
    camera.eye = {eye.x(), eye.z()};
    camera.height = eye.y();
}
void Preview::cameraChanged() {
    render();
    if (changed)
        changed();
}
void Preview::toggleProjection() {
    if (isPlaying() || pane != Pane::Free)
        return;
    endDrag();
    orthographic = !orthographic;
    cameraChanged();
}
void Preview::snapView(int axis, int sign) {
    const auto pivot = orbitPivot();
    orthographic = true;
    // Front is viewed from +Z, right from +X, and top from +Y.
    switch (axis) {
    case 0:
        camera.heading = sign > 0 ? 180 : 0;
        break;
    case 1:
        camera.heading = -90;
        break;
    case 2:
        camera.heading = -90 * sign;
        break;
    }
    camera.pitch = axis == 1 ? -90 * sign : 0;
    setEye(pivot - viewCamera().forward * orbitDistance);
    cameraChanged();
}
void Preview::frameScene() {
    frameObjects(nullptr);
}
void Preview::frameSelection() {
    frameItems(selected == -1 ? QSet<int>{-1} : selectedObjects);
}
void Preview::frameItems(const QSet<int> &items) {
    if (!items.isEmpty()) frameObjects(&items);
}
void Preview::frameWorld() {
    frameBounds({-worldRadius, -heightLimit, -worldRadius}, {worldRadius, heightLimit, worldRadius}, 12.);
}
void Preview::frameObjects(const QSet<int> *items) {
    if (!game || isPlaying()) return;
    QVector3D low(scene.spawn.x(), scene.ground(scene.spawn), scene.spawn.y());
    QVector3D high = low;
    bool haveBounds = !items || items->contains(-1);
    const int count = editorLevel()->getEntityCount();
    for (int i = 0; i < count; ++i) {
        if (editorLevel()->hiddenObjects.contains(i) || (items && !items->contains(i))) continue;
        const auto &e = *editorLevel()->getEntity(i);
        const QVector3D a(e.aabb_min.x, e.aabb_min.y, e.aabb_min.z);
        const QVector3D b(e.aabb_max.x, e.aabb_max.y, e.aabb_max.z);
        if (!haveBounds) {
            low = a;
            high = b;
            haveBounds = true;
        } else {
            for (int k = 0; k < 3; ++k) {
                low[k] = std::min(low[k], a[k]);
                high[k] = std::max(high[k], b[k]);
            }
        }
    }
    if (haveBounds) frameBounds(low, high, low == high ? 12. : .5, items != nullptr);
}
QRect Preview::navigationRect() const {
    if (pane != Pane::Free) return {};
    auto *bar = findChild<QWidget *>("CanvasNavigation", Qt::FindDirectChildrenOnly);
    return bar && bar->isVisible() ? bar->geometry() : QRect{};
}
void Preview::frameBounds(QVector3D low, QVector3D high, double minimumDistance, bool selection) {
    if (isPlaying() || !game || imageRect().isEmpty()) return;
    needsFrame = false;
    resetNavigation();
    const auto view = viewCamera();
    const auto pivot = (low + high) * .5f;
    const double aspect = double(width()) / height();
    // Keep the orbit pivot centered, with the selected bounds above the
    // navigation strip even in the smaller free pane of Quad View.
    const auto bar = navigationRect();
    const double verticalFit = selection && !bar.isEmpty()
        ? std::max(2.4, height() / std::max(1., bar.top() - height() * .5 - 4.)) : 2.4;
    orbitDistance = minimumDistance;
    for (float x : {low.x(), high.x()})
        for (float y : {low.y(), high.y()})
            for (float z : {low.z(), high.z()}) {
                const auto p = QVector3D(x, y, z) - pivot;
                const double span = std::max(2.4 * std::abs(QVector3D::dotProduct(view.right, p)) / aspect,
                                             verticalFit * std::abs(QVector3D::dotProduct(view.up, p)));
                const double front = -QVector3D::dotProduct(view.forward, p);
                if (pane == Pane::Free)
                    orbitDistance = std::max({orbitDistance, front + .2, span + std::max(0., front)});
                else
                    orbitDistance = std::max(orbitDistance, span);
            }
    setEye(pivot - view.forward * orbitDistance);
    cameraChanged();
}
std::optional<int> Preview::setMode(Mode next) {
    if (next == mode) return {};
    if (next == Playing) {
        if (mode == Editing) {
            failed=false; inventory.clear(); completed.clear(); inside.clear(); prompt.clear(); message.clear(); ending.clear();
            currentRoom=world.entry;
        } else if (currentRoom!=world.entry) {
            mode=Playing;
            buildLevel(visibleScene());
            mode=Paused;
        }
        const auto &candidate = currentRoom==world.entry ? scene : world.rooms.constFind(currentRoom).value();
        const auto blocker = blockerAt(mode == Editing ? scene.spawn : pausedPlayer.eye, &candidate);
        if (blocker) {
            if (currentRoom!=world.entry) buildLevel(scene);
            return blocker;
        }
        inspectionCamera = camera;
        if (mode == Editing) {
            arena.reset();
            if (scene.arena) arena.emplace(scene,library);
            beforePlay = {camera, orbitDistance, orthographic};
            for (auto it = billboardData.cbegin(); it != billboardData.cend(); ++it)
                static_cast<pico_studio::SceneBillboard *>(editorLevel()->getEntity(it.key()))->setTime(0);
            camera = {scene.spawn, scene.heading, scene.eyeHeight};
        } else {
            camera = pausedPlayer;
        }
    } else if (next == Paused) {
        pausedPlayer = camera;
        camera = inspectionCamera;
    } else {
        camera = beforePlay.pose;
        orbitDistance = beforePlay.orbitDistance;
        orthographic = beforePlay.orthographic;
    }
    const bool starting = next==Playing && mode==Editing;
    mode = next;
    if (starting) runRules("start");
    if (next!=Playing && currentRoom!=world.entry) buildLevel(scene);
    if (next==Playing) { restoreHidden(); updateFeedback(false); tickArena(0,false); }
    else {
        syncVisibility();
        if (next==Editing) { arena.reset(); world={}; currentRoom.clear(); }
    }
    resetNavigation();
    render();
    return {};
}

std::optional<int> Preview::blockerAt(QPointF p, const Scene *candidate) const {
    return playerBlocker(candidate ? *candidate : visibleScene(), library, *editorLevel(), p,
                         completed.value(currentRoom));
}
bool Preview::walkable(QPointF p) const {
    const auto &room = visibleScene();
    if (room.hasTerrain() && room.ground(p)-room.ground(camera.eye) > QLineF(p,camera.eye).length()+.00001)
        return false; // Walk down steep banks, but reject climbs over 45 degrees.
    return std::abs(p.x()) <= worldRadius && std::abs(p.y()) <= worldRadius && !(arena && arena->occupied(p)) && !blockerAt(p);
}
void Preview::step() {
    const double dt = std::min<qint64>(elapsed.restart(), 50) / 1000.;
    if (isPlaying() && !ending.isEmpty()) return;
    if (drawingRegion() || startDrag || drag || gizmo.active() || liftY || orbitMouse)
        return; // Hold the view steady while positioning an instance.
    const int turn = int(keys.contains(Qt::Key_Right)) - int(keys.contains(Qt::Key_Left));
    camera.heading = std::remainder(camera.heading + turn * 100 * dt, 360.);
    const int forward = int(keys.contains(Qt::Key_W) || keys.contains(Qt::Key_Up)) -
                        int(keys.contains(Qt::Key_S) || keys.contains(Qt::Key_Down));
    const int side = int(keys.contains(Qt::Key_D)) - int(keys.contains(Qt::Key_A));
    const double a = qDegreesToRadians(camera.heading);
    if (!isPlaying()) {
        const int lift = int(keys.contains(Qt::Key_E)) - int(keys.contains(Qt::Key_Q));
        if (!forward && !side && !lift && !turn)
            return;
        const double tilt = qDegreesToRadians(camera.pitch);
        QVector3D delta(forward * std::cos(tilt) * std::cos(a) - side * std::sin(a),
                        forward * std::sin(tilt) + lift,
                        forward * std::cos(tilt) * std::sin(a) + side * std::cos(a));
        delta = delta.normalized() * (keys.contains(Qt::Key_Shift) ? 14.0 : 4.0) * dt;
        camera.eye += QPointF(delta.x(), delta.z());
        camera.height += delta.y();
        render();
        if (changed)
            changed();
        return;
    }
    const double speed = 3.0 * dt / std::max(1.0, std::hypot(forward, side));
    QPointF delta((forward * std::cos(a) - side * std::sin(a)) * speed,
                        (forward * std::sin(a) + side * std::cos(a)) * speed);
    const auto &room = visibleScene();
    const double length = std::hypot(delta.x(),delta.y());
    if (room.hasTerrain() && length > .00001) {
        const double grade = (room.ground(camera.eye+delta)-room.ground(camera.eye))/length;
        delta *= std::clamp(1.0-grade*.25,.85,1.15);
    }
    if (delta.x() != 0 && walkable({camera.eye.x() + delta.x(), camera.eye.y()}))
        camera.eye.rx() += delta.x();
    if (delta.y() != 0 && walkable({camera.eye.x(), camera.eye.y() + delta.y()}))
        camera.eye.ry() += delta.y();
    updateFeedback(false);
    tickArena(dt, false);
    for (auto it = billboardData.cbegin(); it != billboardData.cend(); ++it)
        static_cast<pico_studio::SceneBillboard *>(game->current_level->getEntity(it.key()))->advanceTime(dt);
    game->update();
    render();
    if (changed)
        changed();
}
void Preview::render() {
    if (!game || game->current_level->getEntityCount() != visibleScene().objects.size() || imageRect().isEmpty())
        return;
    if (isPlaying()) {
        Camera &cam = *game->getCamera();
        pico_studio::v3::setView(cam, camera.eye.x(), camera.eye.y(), camera.heading, visibleScene().eyeHeight);
        cam.height += std::max<double>(visibleScene().ground(camera.eye), editorLevel()->roadHeight(camera.eye.x(), camera.eye.y()));
        camera.height = cam.height;
    }
    auto view = viewCamera();
    if (isPlaying()) {
        const Vector screen = game->draw->getDisplaySize();
        view.size = QSize(int(screen.x), int(screen.y));
        view.nearDepth = .1f;
    }
    QElapsedTimer timer;
    timer.start();
    editorLevel()->drawScene(*game, visibleScene(), library, view, visiting() ? QSet<int>{} : selectedObjects, isPlaying(), gridVisible, shading);
    if (isPlaying() && arena) editorLevel()->drawArena(*arena,library);
    lastRenderMs = timer.nsecsElapsed()/1e6;
    update();
}
void Preview::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    if (!isPlaying())
        render();
}
void Preview::setSelected(int index, const QSet<int> &objects) {
    if (selected == index && selectedObjects == objects)
        return;
    endDrag();
    selected = index;
    selectedObjects = objects;
    render();
}
QRect Preview::imageRect() const {
    if (!isPlaying())
        return rect();
    const int side = std::min(width(), height());
    return QRect((width() - side) / 2, (height() - side) / 2, side, side);
}
QPoint Preview::framePixel(QPointF pixel) const {
    const QRect target = imageRect();
    if (!target.contains(pixel.toPoint()))
        return {-1, -1};
    const QPoint local = pixel.toPoint() - target.topLeft();
    const QSize size = editorLevel()->image().size();
    return {int((local.x() + .5) * size.width() / target.width()),
            int((local.y() + .5) * size.height() / target.height())};
}
std::optional<QVector3D> Preview::placementAt(QPointF pixel) const {
    return projectPlacement(pixel, false);
}
std::optional<QVector3D> Preview::groundAt(QPointF pixel) const {
    return projectPlacement(pixel, true);
}
std::optional<QVector3D> Preview::projectPlacement(QPointF pixel, bool groundOnly) const {
    if (visiting() || !game || !imageRect().contains(pixel.toPoint())) return {};
    auto view = viewCamera();
    const auto frame = framePixel(pixel);
    view.size = editorLevel()->image().size();
    if (view.size.isEmpty()) return {};
    const QPointF sample = QPointF(frame) + QPointF(.5, .5);
    float depth = editorLevel()->depthAt(frame);
    if (scene.hasTerrain() && (groundOnly || !std::isfinite(depth))) {
        auto origin = view.eye + view.offsetAt(sample,0);
        auto direction = view.offsetAt(sample,1) - view.offsetAt(sample,0);
        if (auto hit = scene.intersectGround(origin, direction, view.nearDepth)) return hit;
    }
    if (groundOnly || !std::isfinite(depth)) {
        const auto origin = view.eye + view.offsetAt(sample, 0);
        const auto direction = view.offsetAt(sample, 1) - view.offsetAt(sample, 0);
        if (std::abs(direction.y()) > .0001f)
            depth = -origin.y() / direction.y();
        else if (view.orthographic)
            depth = orbitDistance; // Front and side views place on their editing plane.
        else return {};
        if (depth < view.nearDepth) return {};
    }
    auto p = view.eye + view.offsetAt(sample, depth);
    if (groundOnly) p.setY(0);
    if (std::abs(p.x()) > worldRadius || std::abs(p.z()) > worldRadius ||
        std::abs(p.y()) > heightLimit) return {};
    return p;
}
int Preview::hitAt(QPointF pixel) const {
    // Match the layout view's -1 start marker and -2 empty space.
    if (hitsStart(pixel)) return -1;
    return objectAt(pixel);
}
bool Preview::hitsStart(QPointF pixel) const {
    const auto start=startPixel();
    return start && QLineF(*start,pixel).length()<=13;
}
int Preview::objectAt(QPointF pixel) const {
    const int hit = game && !visiting() ? editorLevel()->pick(framePixel(pixel)) : -1;
    return hit >= 0 && scene.objects[hit].selectable() ? hit : -2;
}
QSet<int> Preview::objectsInRegion(const QPainterPath &path) const {
    QSet<int> hits;
    const QRect target = imageRect();
    if (visiting() || !game || target.isEmpty()) return hits;
    const auto *level = editorLevel();
    const auto &image = level->image();
    QTransform toFrame;
    toFrame.scale(double(image.width()) / target.width(), double(image.height()) / target.height());
    toFrame.translate(-target.x(), -target.y());
    const QRegion mask(toFrame.map(path).toFillPolygon().toPolygon(), Qt::OddEvenFill);
    for (const QRect &span : mask.intersected(image.rect())) {
        for (int y = span.top(); y <= span.bottom(); ++y)
            for (int x = span.left(); x <= span.right(); ++x) {
                const int id = level->pick({x, y});
                if (id >= 0 && scene.objects[id].selectable()) hits.insert(id);
            }
    }
    return hits;
}
// Exact right angles must leave the perpendicular coordinate untouched. Even
// a tiny cosine residual would make the editor snap an otherwise stationary axis.
static double axisComponent(double value) {
    return std::abs(value) < 1e-12 ? 0. : value;
}

std::optional<QPointF> Preview::startPixel() const {
    if (!game || isPlaying() || visiting()) return {};
    const auto view=viewCamera();
    const auto pos=view.toView({float(scene.spawn.x()),float(scene.ground(scene.spawn)),float(scene.spawn.y())});
    if (pos.z()<view.nearDepth) return {};
    const auto pixel=view.project(pos);
    if (!rect().adjusted(-14,-14,14,14).contains(pixel.toPoint())) return {};
    return pixel;
}

void Preview::paintStart(QPainter &p) const {
    const auto point=startPixel();
    if (!point) return;
    const auto view=viewCamera();
    const double yaw=qDegreesToRadians(scene.heading);
    const auto origin=view.toView({float(scene.spawn.x()),float(scene.ground(scene.spawn)),float(scene.spawn.y())});
    const QVector3D forward(std::cos(yaw),0,std::sin(yaw));
    const QVector3D direction(QVector3D::dotProduct(forward,view.right),
                              QVector3D::dotProduct(forward,view.up),
                              QVector3D::dotProduct(forward,view.forward));
    const auto delta=view.project(origin+direction*(.05f*origin.z()))-*point;
    const bool active=selected==-1;
    const QColor gold("#ffcf72");
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QColor("#182329"));
    p.setPen(QPen(active ? Qt::white : gold,active ? 2.5 : 1.5));
    p.drawEllipse(*point,12,12);
    if (delta.manhattanLength()>.001)
        marker(p,*point,qRadiansToDegrees(std::atan2(delta.y(),delta.x())),gold);
    else {
        p.setBrush(gold);
        p.drawEllipse(*point,4,4);
    }
    if (active) {
        const bool rotating=showHandles() && gizmo.currentTool()==TransformTool::Rotate;
        const QString label=rotating ? QString("Player start  ·  %1°").arg(scene.heading,0,'f',1) : "Player start";
        const int gap=rotating ? 45 : 17;
        const int w=p.fontMetrics().horizontalAdvance(label)+16;
        QRectF tag(std::clamp(point->x()-w/2.,0.,std::max(0.,double(width()-w))),
                   point->y()<gap+25 ? point->y()+gap : point->y()-gap-24,w,24);
        p.setPen(Qt::NoPen);
        p.setBrush(gold);
        p.drawRoundedRect(tag,5,5);
        p.setPen(QColor("#182329"));
        p.drawText(tag,Qt::AlignCenter,label);
    }
    p.restore();
}

void Preview::dragStart(QPointF pixel) {
    if (!startDrag || !moveStart) return;
    const auto delta=pixel-startDrag->press;
    const auto from=groundAt(startDrag->press), to=groundAt(pixel);
    if (!from || !to) return;
    const auto shift=*to-*from;
    auto target=startDrag->origin+QPointF(shift.x(),shift.z());
    if (delta.manhattanLength()<QApplication::startDragDistance()) target=startDrag->origin;
    target.setX(std::clamp(target.x(),-double(worldRadius),double(worldRadius)));
    target.setY(std::clamp(target.y(),-double(worldRadius),double(worldRadius)));
    moveStart(target);
}

void Preview::mouseDoubleClickEvent(QMouseEvent *e) {
    if (!isPlaying() && e->button()==Qt::MiddleButton) {
        orbitMouse.reset();
        endDrag();
        frameScene();
        e->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(e);
}

void Preview::mousePressEvent(QMouseEvent *e) {
    if (isPlaying() && !ending.isEmpty()) { e->accept(); return; }
    if (isPlaying() && arena && e->button()==Qt::LeftButton) {
        setFocus(); tickArena(0,true); render(); e->accept(); return;
    }
    if (!isPlaying() && e->button() == Qt::MiddleButton) {
        endDrag();
        setFocus();
        orbitMouse = e->position();
        navigation=Navigation::Pan;
        if (e->modifiers().testFlags(Qt::ShiftModifier|Qt::ControlModifier) && game) {
            navigation=Navigation::Zoom;
            zoomAnchor=e->position();
            zoomDepth=editorLevel()->depthAt(framePixel(zoomAnchor));
        } else if (pane==Pane::Free && e->modifiers().testFlag(Qt::ShiftModifier))
            navigation=Navigation::Orbit;
        setCursor(navigation==Navigation::Zoom ? Qt::SizeVerCursor : Qt::ClosedHandCursor);
        update();
        e->accept();
        return;
    }
    if (pane == Pane::Free && !isPlaying() && e->buttons().testFlags(Qt::LeftButton | Qt::RightButton) &&
        (e->button() == Qt::LeftButton || e->button() == Qt::RightButton)) {
        // Either button can arrive first. Cancel its pending single-button action.
        const int keepSelection = drag && !drag->moving ? drag->previousSelection : selected;
        const auto keepObjects = drag && !drag->moving ? drag->previousObjects : selectedObjects;
        endDrag();
        lookPress.reset();
        looking = false;
        if (selectRegion && !keepObjects.isEmpty() && selectedObjects != keepObjects)
            selectRegion(keepObjects, SelectOperation::Replace);
        if (select && selected != keepSelection)
            select(keepSelection);
        setFocus();
        liftY = e->position().y();
        setCursor(Qt::SizeVerCursor);
        e->accept();
        return;
    }
    if (e->button() == Qt::RightButton) {
        setFocus();
        lookPress = lastLook = e->position();
        looking = false;
        e->accept();
        return;
    }
    if (e->button() == Qt::LeftButton) {
        setFocus();
        const int axis = isPlaying() || pane != Pane::Free
                             ? 0
                             : orientationAxisAt(e->position() - QPointF(width() - 49, 49), viewRotation());
        if (axis) {
            snapView(std::abs(axis) - 1, axis > 0 ? 1 : -1);
            setFocus();
            e->accept();
            return;
        }
        if (select && !e->modifiers().testFlag(Qt::ControlModifier) && hitsStart(e->position())) {
            select(-1);
            if (gizmo.currentTool()==TransformTool::Rotate) {
                if (auto frame=gizmoFrame()) gizmo.pressStart(*frame,e->position());
            } else startDrag=StartDrag{e->position(),scene.spawn};
            setCursor(Qt::ClosedHandCursor);
            e->accept();
            return;
        }
        const auto frame = gizmoFrame();
        if (frame && !e->modifiers().testFlag(Qt::ControlModifier) && imageRect().contains(e->position().toPoint()) &&
            (frame->startHeading ? gizmo.pressStart(*frame,e->position()) :
             gizmo.press(*frame, selected, scene.objects[selected], e->position()))) {
            setCursor(Qt::ClosedHandCursor);
            e->accept();
            return;
        }
        const int hit = objectAt(e->position());
        if (hit >= 0 && select) {
            const int previousSelection = selected;
            const auto previousObjects = selectedObjects;
            select(hit);
            // Remember a grid hit for a possible two-button camera lift too.
            const double yaw = qDegreesToRadians(camera.heading);
            const double depth = editorLevel()->depthAt(framePixel(e->position()));
            drag = Drag{hit,
                        previousSelection, previousObjects,
                        e->position(),
                        scene.objects[hit].position,
                        {axisComponent(std::cos(yaw)), axisComponent(std::sin(yaw))},
                        scene.objects[hit].height,
                        depth,
                        viewCamera().unitsPerPixel(depth),
                        pane == Pane::Free && e->modifiers().testFlag(Qt::ShiftModifier),
                        e->modifiers().testFlag(Qt::ControlModifier)};
            e->accept();
            return;
        }
    }
    QWidget::mousePressEvent(e);
}
void Preview::dragTo(QPointF pixel) {
    if (!drag || !moveObject || scene.objects[drag->index].placement)
        return;
    const auto delta = pixel - drag->press;
    if (!drag->moving && delta.manhattanLength() < QApplication::startDragDistance())
        return;
    if (drag->copy) {
        auto copy = *drag; // Rebuilding the preview for the new objects ends the old drag.
        copy.index = duplicate ? duplicate() : -1;
        if (copy.index < 0) { endDrag(); return; }
        copy.copy = false;
        drag = copy;
    }
    auto &d = *drag;
    d.moving = true;
    setCursor(Qt::ClosedHandCursor);
    const QPointF right(-d.forward.y(), d.forward.x());
    QPointF pos = d.position + right * (delta.x() * d.unitsPerPixel);
    const double up = -delta.y() * d.unitsPerPixel;
    double height = d.height;
    if (d.alongGround)
        pos += d.forward * (viewCamera().orthographic ? up : std::max(0.1 - d.depth, up));
    else {
        const double tilt = qDegreesToRadians(camera.pitch);
        height += up * axisComponent(std::cos(tilt));
        pos -= d.forward * (up * axisComponent(std::sin(tilt)));
    }
    const auto bound = [](double n) {
        return std::clamp(n, -double(worldRadius), double(worldRadius));
    };
    moveObject(d.index, {bound(pos.x()), bound(pos.y())}, std::clamp(height, -double(heightLimit), double(heightLimit)));
}
void Preview::wheelEvent(QWheelEvent *e) {
    if (isPlaying() && !ending.isEmpty()) { e->accept(); return; }
    if (isPlaying() || startDrag || drag || gizmo.active() || lookPress || liftY || orbitMouse || !game) {
        e->ignore();
        return;
    }
    const double steps = e->pixelDelta().y() ? e->pixelDelta().y() / 100. : e->angleDelta().y() / 120.;
    if (steps == 0) {
        e->ignore();
        return;
    }
    zoomAt(std::pow(1.25, std::clamp(steps, -8., 8.)), e->position(),
           editorLevel()->depthAt(e->position().toPoint()));
    e->accept();
}
void Preview::zoomBy(double factor) {
    if (!isPlaying() && game && !imageRect().isEmpty())
        zoomAt(factor, QRectF(imageRect()).center(), orbitDistance);
}
void Preview::zoomAt(double factor, QPointF pixel, float depth) {
    const auto view = viewCamera();
    if (!std::isfinite(depth)) {
        const auto ray = view.offsetAt(pixel, 1);
        const float dy = orthographic ? view.forward.y() : ray.y();
        const float originY = view.eye.y() + (orthographic ? ray.y() - view.forward.y() : 0);
        const float ground = std::abs(dy) > 1e-5 ? -originY / dy : -1;
        depth = ground > .1 && ground < 4 * orbitDistance ? ground : orbitDistance;
    }
    const auto anchor = view.eye + view.offsetAt(pixel, depth);
    const double newDistance = std::clamp(orbitDistance * factor, .15, 5000.);
    const float ratio = newDistance / orbitDistance;
    orbitDistance = newDistance;
    setEye(anchor - viewCamera().offsetAt(pixel, pane == Pane::Free ? depth * ratio : depth));
    cameraChanged();
}
void Preview::liftCamera(double y) {
    const double dy = *liftY - y;
    liftY = y;
    if (dy == 0)
        return;
    camera.height += 8.0 * dy / imageRect().height();
    render();
}
void Preview::orbitTo(QPointF pixel) {
    const auto delta = pixel - *orbitMouse;
    if (delta.isNull()) return;
    orbitMouse = pixel;
    const auto view = viewCamera();
    if (navigation==Navigation::Zoom) {
        const double before=orbitDistance;
        zoomAt(std::exp(std::clamp(delta.y()*.012,-2.,2.)),zoomAnchor,zoomDepth);
        if (pane==Pane::Free) zoomDepth*=orbitDistance/before;
    } else if (navigation==Navigation::Pan) {
        setEye(view.eye + (-view.right * delta.x() + view.up * delta.y()) * view.unitsPerPixel(orbitDistance));
    } else {
        const auto pivot = orbitPivot();
        camera.heading = std::remainder(camera.heading - delta.x() * .3, 360.);
        camera.pitch = std::clamp(camera.pitch + delta.y() * .3, -90., 90.);
        setEye(pivot - viewCamera().forward * orbitDistance);
    }
    cameraChanged();
}
void Preview::lookTo(QPointF pixel) {
    if (!looking && (pixel - *lookPress).manhattanLength() < QApplication::startDragDistance()) return;
    looking = true;
    if (isPlaying() && arena) {
        camera.heading=std::remainder(camera.heading+(pixel-lastLook).x()*.3,360.);
        lastLook=pixel; tickArena(0,false); render(); return;
    }
    if (isPlaying() || pane != Pane::Free || pixel == lastLook) return;
    setCursor(Qt::ClosedHandCursor);
    const auto delta = pixel - lastLook;
    camera.heading = std::remainder(camera.heading + delta.x() * .3, 360.);
    camera.pitch = std::clamp(camera.pitch - delta.y() * .3, -89., 89.);
    lastLook = pixel;
    cameraChanged();
}
void Preview::mouseMoveEvent(QMouseEvent *e) {
    if (isPlaying() && !ending.isEmpty()) { e->accept(); return; }
    if (startDrag) {
        dragStart(e->position());
        e->accept();
        return;
    }
    if (orbitMouse) {
        orbitTo(e->position());
        e->accept();
        return;
    }
    if (liftY) {
        liftCamera(e->position().y());
        e->accept();
        return;
    }
    if (lookPress && e->buttons().testFlag(Qt::RightButton)) {
        lookTo(e->position());
        e->accept();
        return;
    }
    if (gizmo.active())
        gizmo.move(e->position());
    else if (e->buttons().testFlag(Qt::LeftButton))
        dragTo(e->position());
}
void Preview::mouseReleaseEvent(QMouseEvent *e) {
    if (isPlaying() && !ending.isEmpty()) { e->accept(); return; }
    if (startDrag && e->button()==Qt::LeftButton) {
        dragStart(e->position());
        endDrag();
        e->accept();
        return;
    }
    if (orbitMouse && e->button() == Qt::MiddleButton) {
        orbitTo(e->position());
        orbitMouse.reset();
        update();
        unsetCursor();
        e->accept();
        return;
    }
    if (liftY && (e->button() == Qt::LeftButton || e->button() == Qt::RightButton)) {
        liftCamera(e->position().y());
        liftY.reset();
        unsetCursor();
        e->accept();
        return;
    }
    if (lookPress && e->button() == Qt::RightButton) {
        lookTo(e->position());
        const bool click = !looking;
        lookPress.reset();
        looking = false;
        unsetCursor();
        const int hit = hitAt(e->position());
        if (click && assetMenu)
            assetMenu(hit, e->globalPosition().toPoint());
        e->accept();
        return;
    }
    if (e->button() == Qt::LeftButton && (gizmo.active() || drag)) {
        if (gizmo.active())
            gizmo.move(e->position());
        else
            dragTo(e->position());
        endDrag();
        e->accept();
        return;
    }
    QWidget::mouseReleaseEvent(e);
}
void Preview::endDrag() {
    startDrag.reset();
    gizmo.release();
    drag.reset();
    unsetCursor();
}
void Preview::contextMenuEvent(QContextMenuEvent *e) {
    if (isPlaying() && !ending.isEmpty()) { e->accept(); return; }
    if (e->reason() == QContextMenuEvent::Mouse) {
        e->accept();
        return;
    }
    const int hit = e->reason() == QContextMenuEvent::Keyboard ? selected : hitAt(e->pos());
    if (assetMenu)
        assetMenu(hit, e->globalPos());
}
std::optional<GizmoFrame> Preview::gizmoFrame() const {
    if (!game || visiting() || !showHandles() || selected < -1 || selected >= scene.objects.size() ||
        (isPlaying() && (selected==-1 || editorLevel()->hiddenObjects.contains(selected))))
        return {};
    const auto *object=selected>=0 ? &scene.objects[selected] : nullptr;
    if (object ? object->placement.has_value() : gizmo.currentTool()!=TransformTool::Rotate) return {};
    const auto view = viewCamera();
    const auto pos=object ? object->position : scene.spawn;
    const auto position = view.toView({float(pos.x()), object ? float(object->height) : 0.f, float(pos.y())});
    if (position.z() < view.nearDepth)
        return {};
    const QRect target = imageRect();
    const QPointF pivot = target.topLeft() + view.project(position);
    GizmoFrame frame{pivot, {}, {}, {}, view.unitsPerPixel(position.z()), view.right, view.up};
    frame.forward = view.forward;
    frame.viewport = target;
    if (gizmo.currentTool() == TransformTool::Scale) {
        const auto bar = navigationRect();
        if (!bar.isEmpty() && pivot.x() >= bar.left() - 60 && pivot.x() <= bar.right() + 60)
            frame.viewport.setBottom(bar.top());
    }
    if (!view.orthographic) {
        frame.perspectiveOffset = (pivot - QRectF(target).center()) / target.height();
        frame.perspectiveDepth = position.z();
    }
    if (!object) {
        frame.yawOnly=true;
        frame.startHeading=scene.heading;
        return frame;
    }
    frame.scaleOrientation = object->orientation();
    frame.yawOnly = object->terrain || !library.constFind(object->asset)->billboard.isEmpty();
    auto guide = [&](QVector3D axis) {
        const auto v = frame.projectAxis(axis);
        const double length = std::hypot(v.x(), v.y());
        return length < 0.04 ? QPointF{} : v / length;
    };
    frame.x = guide({1,0,0});
    frame.y = guide({0,1,0});
    frame.z = guide({0,0,1});
    return frame;
}
void Preview::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), QColor("#152026"));
    if (!game)
        return;
    const auto target = imageRect();
    p.setClipRect(target);
    p.drawImage(target, editorLevel()->image());
    if (orbitMouse && navigation==Navigation::Orbit) {
        p.setPen(QPen(QColor("#123429"),1.5));
        p.setBrush(QColor("#63edb0"));
        p.drawEllipse(rect().center(),4,4);
    }
    if (const auto frame = gizmoFrame())
        gizmo.paint(p, *frame);
    paintStart(p);
    if (terrainCursor && !isPlaying()) {
        auto view=viewCamera();
        QPolygonF ring;
        for (int i=0;i<=64;++i) {
            double a=M_PI*i/32;
            auto point=terrainCursor->center+terrainCursor->radius*QPointF(std::cos(a),std::sin(a));
            auto v=view.toView({float(point.x()),float(scene.ground(point)),float(point.y())});
            if (v.z()<view.nearDepth) { ring.clear(); break; }
            ring.append(view.project(v));
        }
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor("#173441"),4));
        p.drawPolyline(ring);
        p.setPen(QPen(QColor("#ffda72"),2));
        p.drawPolyline(ring);
    }
    if (!isPlaying() && pane == Pane::Free)
        drawOrientation(p, QPointF(width() - 49, 49), viewRotation());
    drawSelectionRegion(p);
    if (isPlaying()) paintHud(p,target);
}
void Preview::keyPressEvent(QKeyEvent *e) {
    if (isPlaying() && !ending.isEmpty()) {
        if (!e->isAutoRepeat() && (e->key()==Qt::Key_Return || e->key()==Qt::Key_Enter))
        {
            if (levelEnded) levelEnded(currentRoom,failed);
            else restartGame();
        }
        e->accept();
        return;
    }
    if (isPlaying() && arena && e->key()==Qt::Key_Space) {
        if (!e->isAutoRepeat()) { tickArena(0,true); render(); }
        e->accept(); return;
    }
    if (isPlaying() && e->key()==Qt::Key_E) {
        if (!e->isAutoRepeat()) { updateFeedback(true); render(); }
        e->accept(); return;
    }
    if (pane == Pane::Free && !isPlaying() && e->modifiers().testFlag(Qt::KeypadModifier)) {
        const int sign = e->modifiers().testFlag(Qt::ControlModifier) ? -1 : 1;
        switch (e->key()) {
        case Qt::Key_5:
            if (!e->isAutoRepeat())
                toggleProjection();
            return;
        case Qt::Key_1:
            snapView(2, sign);
            return;
        case Qt::Key_3:
            snapView(0, sign);
            return;
        case Qt::Key_7:
            snapView(1, sign);
            return;
        }
    }
    if (clock.isActive()) {
        keys.insert(e->key());
        e->accept();
    } else
        QWidget::keyPressEvent(e);
}
void Preview::keyReleaseEvent(QKeyEvent *e) {
    if (!e->isAutoRepeat())
        keys.remove(e->key());
}
void Preview::focusOutEvent(QFocusEvent *e) {
    endDrag();
    keys.clear();
    liftY.reset();
    orbitMouse.reset();
    lookPress.reset();
    looking = false;
    QWidget::focusOutEvent(e);
}

void Preview::restoreHidden() {
    auto *level=editorLevel();
    level->hiddenObjects.clear();
    const auto &objects=visibleScene().objects;
    if (visibleScene().arena)
        for (int i=0;i<objects.size();++i)
            if (objects[i].asset=="humanoid") level->hiddenObjects.insert(i);
    for (int i : eventObjects)
        if (objects[i].event.remove && completed.value(currentRoom).contains(objects[i].event.id))
            level->hiddenObjects.insert(i);
    level->invalidateShadows();
}

void Preview::runRules(const QString &trigger) {
    if (!ending.isEmpty() || visibleScene().rules.isEmpty()) return;
    RuleContext ctx{inventory,message,ending,arena ? arena->score : 0,
                    arena ? &arena->shield : nullptr,arena ? arena->rules.shield : 0};
    ctx.run(visibleScene().rules,trigger);
    if (ctx.failed) failed=true;
    if (ctx.chime) playChime(chime,this);
    if (ctx.notified) messageTime.start();
    if (!ending.isEmpty()) keys.clear();
}

void Preview::tickArena(double dt, bool fire) {
    if (!arena || !ending.isEmpty()) return;
    const int score=arena->score, shield=arena->shield;
    if (arena->advance(dt,camera.eye,qDegreesToRadians(camera.heading),fire)) {
        playChime(chime,this);
        runRules("hit");
    }
    if (arena->score!=score) runRules("out");
    if (arena->shield<shield) runRules("damage");
    if (!ending.isEmpty()) return;
    if (arena->score==arena->rivals.size()) ending="Arena cleared!";
    else if (arena->shield<=0) { failed=true; ending="Shield depleted"; }
    if (!ending.isEmpty()) keys.clear();
}

void Preview::restartGame() {
    inventory.clear(); completed.clear(); inside.clear();
    keys.clear(); ending.clear(); message.clear(); prompt.clear();
    currentRoom = world.entry;
    camera = {scene.spawn, scene.heading, scene.eyeHeight};
    if (scene.arena) arena.emplace(scene,library);
    tickArena(0,false);
    buildLevel(scene);
    runRules("start");
    updateFeedback(false);
    render();
}

void Preview::updateFeedback(bool interact) {
    if (!ending.isEmpty()) return;
    if (!message.isEmpty() && messageTime.elapsed()>=2500) message.clear();
    const auto &objects=visibleScene().objects;
    auto *level=editorLevel();
    int nearest=-1, touched=-1;
    const double ground = std::max<double>(visibleScene().ground(camera.eye), editorLevel()->roadHeight(camera.eye.x(), camera.eye.y()));
    double best=1.4*1.4;
    QSet<QString> nearby;
    for (int i : eventObjects) {
        const auto &rule=objects[i].event;
        if (completed.value(currentRoom).contains(rule.id)) continue;
        auto *ent=level->getEntity(i);
        if (ent->aabb_max.y < ground || ent->aabb_min.y > ground+1.4) continue;
        const auto p=camera.eye;
        double dx=std::max({0.,ent->aabb_min.x-p.x(),p.x()-ent->aabb_max.x});
        double dz=std::max({0.,ent->aabb_min.z-p.y(),p.y()-ent->aabb_max.z});
        double distance=dx*dx+dz*dz;
        if (rule.trigger=="touch" && distance<=.25*.25) {
            if (inside.contains(rule.id)) nearby.insert(rule.id);
            else if (touched<0) touched=i;
        }
        if (rule.trigger=="interact" && distance<=best && (nearest<0 || distance<best)) {
            nearest=i; best=distance;
        }
    }
    inside=nearby;
    prompt.clear();
    if (nearest>=0) {
        const auto &label=objects[nearest].event.prompt;
        prompt="E: "+(label.isEmpty() ? QString("Interact") : label);
    }
    int chosen=interact && nearest>=0 ? nearest : touched;
    if (chosen<0) return;
    const auto rule=objects[chosen].event;
    if (chosen==touched) inside.insert(rule.id);
    bool passed=rule.required.isEmpty() || inventory.contains(rule.required);
    message=passed ? rule.message : rule.otherwise;
    messageTime.start();
    if (!passed) return;
    // A live edit can obstruct the return door after Play's initial checks.
    // Reject the transition before granting items or consuming a one-shot event.
    if (!rule.finish && !rule.destination.isEmpty()) {
        const auto dest = world.rooms.constFind(rule.destination);
        if (dest == world.rooms.cend()) {
            message="Stop and restart Play to load the destination."; return;
        }
        const auto &target = rule.destination == world.entry ? scene : dest.value();
        auto removed = completed.value(rule.destination);
        if (rule.destination == currentRoom && rule.remove) removed.insert(rule.id);
        if (!playerStartError(target, library, removed).isEmpty()) {
            message="Destination blocked. Check Player start."; return;
        }
    }
    if (rule.sound) playChime(chime, this);
    if (!rule.give.isEmpty()) inventory.insert(rule.give);
    if (rule.once || rule.remove) {
        completed[currentRoom].insert(rule.id);
        if (chosen==nearest) prompt.clear();
    }
    if (rule.remove) { level->hiddenObjects.insert(chosen); level->invalidateShadows(); }
    runRules(rule.trigger);
    if (!rule.give.isEmpty()) runRules("pickup");
    if (!ending.isEmpty()) return;
    if (rule.finish) {
        ending = message.isEmpty() ? QStringLiteral("Level complete") : message;
        keys.clear();
        return;
    }
    if (!rule.destination.isEmpty()) {
        currentRoom=rule.destination;
        inside.clear(); prompt.clear();
        const auto &room=visibleScene();
        camera={room.spawn,room.heading,room.eyeHeight}; buildLevel(room); runRules("start");
    }
}

void Preview::paintHud(QPainter &p, QRect target) const {
    if (target.isEmpty()) return;
    p.save(); p.translate(target.topLeft()); p.scale(target.width()/320.,target.height()/320.);
    QFont font=p.font(); font.setPixelSize(12); p.setFont(font);
    if (!ending.isEmpty()) {
        p.fillRect(QRect(0,0,320,320), QColor(14,32,38,218));
        p.setPen(QColor("#ffe6a4"));
        font.setBold(true); font.setPixelSize(19); p.setFont(font);
        p.drawText(QRect(14,32,292,142), Qt::AlignBottom|Qt::AlignHCenter|Qt::TextWordWrap|Qt::TextWrapAnywhere, ending);
        font.setBold(false); font.setPixelSize(12); p.setFont(font); p.setPen(Qt::white);
        p.drawText(QRect(0,190,320,24), Qt::AlignCenter, levelEnded ? "Enter to continue" : "Enter to play again");
        p.restore();
        return;
    }
    if (arena) arena->paint(p,camera.eye,qDegreesToRadians(camera.heading));
    const QFontMetrics metrics(font);
    const auto &hud=world.hud;
    int bottom=316;
    const QColor panel("#18232b");
    if (!hud.item.isEmpty() && inventory.contains(hud.item)) {
        const int w=std::min(312,metrics.horizontalAdvance(hud.item)+22);
        int x=hud.corner.endsWith("right") ? 316-w : 4;
        int y=hud.corner.startsWith("Bottom") ? 298 : 4;
        p.fillRect(x,y,w,18,panel); p.setPen(Qt::white);
        p.drawText(x+18,y+13,hud.item);
        const QColor gold("#ffcd40");
        p.fillRect(x+3,y+5,6,6,gold); p.fillRect(x+8,y+7,6,2,gold); p.fillRect(x+12,y+8,2,4,gold);
        if (y==298) bottom=y-2;
    }
    for (const auto &label : {prompt,message}) {
        if (label.isEmpty()) continue;
        int w=std::min(312,metrics.horizontalAdvance(label)+10);
        QRect text=metrics.boundingRect(QRect(0,0,w-8,320),Qt::TextWordWrap|Qt::TextWrapAnywhere,label);
        int h=text.height()+4; QRect r((320-w)/2,bottom-h,w,h);
        p.fillRect(r,panel); p.setPen(Qt::white);
        p.drawText(r.adjusted(4,2,-4,-2),Qt::AlignCenter|Qt::TextWordWrap|Qt::TextWrapAnywhere,label);
        bottom=r.top()-2;
    }
    p.restore();
}
