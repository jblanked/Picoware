#include "arena.hpp"
#include "editor_view.hpp"
#include "gpu_raster.hpp"
#include <QtMath>
#include <QPainter>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace {
QRgb rgb565(quint16 v) { return qRgb((v >> 11) * 255 / 31, ((v >> 5) & 63) * 255 / 63, (v & 31) * 255 / 31); }
QVector3D point(Vector v) { return {v.x, v.y, v.z}; }

// All coarser lines coincide with a finer line. At each pixel only the
// nearest line at the finest visible spacing can contribute to the grid.
float gridInk(float coordinate, float footprint) {
    const float distance = std::abs(coordinate);
    const float diameter = 3 * footprint;
    if (diameter >= roadSpacing) return 0;
    const int spacing = diameter < 1 ? 1 : diameter < 7 ? 7 : roadSpacing;
    const int nearest = int(distance / spacing + .5f) * spacing;
    const float gap = std::abs(distance - nearest);
    if (gap >= footprint) return 0;
    float strength;
    if (nearest % roadSpacing == 0)
        strength = 44 * std::min(1.f, roadSpacing / diameter - 1);
    else if (nearest % 7 == 0)
        strength = 29 * std::min(1.f, 7 / diameter - 1);
    else
        strength = 15 * std::min(1.f, 1 / diameter - 1);
    return strength * (1 - gap / footprint);
}

float footprint(float along, float across) {
    return std::max(.0001f, std::sqrt(along * along + across * across));
}
} // namespace
QVector3D EditorCamera::toView(QVector3D p) const {
    p -= eye;
    return {QVector3D::dotProduct(p, right), QVector3D::dotProduct(p, up), QVector3D::dotProduct(p, forward)};
}
float EditorCamera::unitsPerPixel(float depth) const {
    return span * (orthographic ? 1.f : depth) / size.height();
}
QPointF EditorCamera::project(QVector3D v) const {
    return QPointF(size.width() * .5, size.height() * .5) + QPointF(v.x(), -v.y()) / unitsPerPixel(v.z());
}
QVector3D EditorCamera::offsetAt(QPointF pixel, float depth) const {
    const auto offset = pixel - QPointF(size.width() * .5, size.height() * .5);
    return forward * depth + (right * offset.x() - up * offset.y()) * unitsPerPixel(depth);
}

void EditorView::grid(bool visible) {
    // A front or side orthographic view sees the ground edge-on. Draw its
    // vertical construction grid behind the assets, with zero at world origin.
    const bool side = std::abs(camera.forward.x()) > .99999f;
    const bool front = std::abs(camera.forward.z()) > .99999f;
    if (camera.orthographic && std::abs(camera.forward.y()) < 1e-6f && (side || front)) {
        if (!visible) return;
        const auto origin = camera.project(camera.toView({}));
        const double unit = 1. / camera.unitsPerPixel(1);
        const double spacing = unit * (unit >= 8 ? 1 : unit*7 >= 8 ? 7 : roadSpacing);
        QPainter p(&color);
        p.setPen(QColor("#3b484c"));
        for (double x = std::fmod(origin.x(), spacing); x < color.width(); x += spacing)
            p.drawLine(qRound(x), 0, qRound(x), color.height());
        for (double y = std::fmod(origin.y(), spacing); y < color.height(); y += spacing)
            p.drawLine(0, qRound(y), color.width(), qRound(y));
        p.setPen(QColor("#567b64"));
        p.drawLine(qRound(origin.x()), 0, qRound(origin.x()), color.height());
        p.setPen(side ? QColor("#516c88") : QColor("#815c59"));
        p.drawLine(0, qRound(origin.y()), color.width(), qRound(origin.y()));
        return;
    }
    // Intersect successive screen rows with Y=0. Without camera roll the depth
    // is constant across a row. Fade each spacing before it becomes subpixel.
    const auto top = camera.offsetAt({.5, .5}, 1);
    const float unit = camera.unitsPerPixel(1);
    for (int y = 0; y < color.height(); ++y) {
        const auto ray = top - camera.up * (y * unit);
        const float originY = camera.eye.y() + (camera.orthographic ? ray.y() - camera.forward.y() : 0);
        const float dy = camera.orthographic ? camera.forward.y() : ray.y();
        if (std::abs(dy) < 1e-6f)
            continue;
        const float depth = -originY / dy;
        if (depth < camera.nearDepth)
            continue;
        auto world = camera.eye + (camera.orthographic ? ray + camera.forward * (depth - 1) : ray * depth);
        const float pixel = camera.unitsPerPixel(depth);
        const auto step = camera.right * pixel;
        const auto across =
            -camera.up * pixel + (camera.orthographic ? camera.forward : ray) * (camera.up.y() * pixel / dy);
        auto *row = reinterpret_cast<QRgb *>(color.scanLine(y));
        auto *groundDepth = depths.data() + y * color.width();
        // Leave coplanar road faces visible despite projection roundoff.
        const float floorDepth = depth + std::max(.00001f, depth * 1e-6f);
        const float rowWidthX = footprint(step.x(), across.x());
        const float rowWidthZ = footprint(step.z(), across.z());
        const float shearPerPixel = unit * camera.up.y() * pixel / dy;
        for (int x = 0; x < color.width(); ++x, world += step) {
            if (std::abs(world.x()) > worldRadius || std::abs(world.z()) > worldRadius)
                continue;
            groundDepth[x] = floorDepth;
            if (!visible) {
                row[x] = qRgb(48, 56, 60);
                continue;
            }
            // Perspective footprints vary horizontally, especially at the horizon.
            const float shear = x * shearPerPixel;
            const float wx = camera.orthographic ? rowWidthX :
                footprint(step.x(), across.x() + camera.right.x() * shear);
            const float wz = camera.orthographic ? rowWidthZ :
                footprint(step.z(), across.z() + camera.right.z() * shear);
            const float ink = std::max(gridInk(world.x(), wx), gridInk(world.z(), wz));
            const float axisX = std::max(0.f, 1 - std::abs(world.z()) / wz) / std::max(1.f, wz);
            const float axisZ = std::max(0.f, 1 - std::abs(world.x()) / wx) / std::max(1.f, wx);
            row[x] = qRgb(int(48 + ink + 75 * axisX + 8 * axisZ), int(56 + ink + 9 * axisX + 25 * axisZ),
                          int(60 + ink + 68 * axisZ));
        }
    }
}

void EditorView::wireEdge(QPointF a, QPointF b, bool selected) const {
    // Limit projected coordinates before handing near-camera geometry to the Qt rasterizer.
    const QPointF delta = b - a;
    double enter = 0., leave = 1.;
    auto clip = [&](double start, double step, int extent) {
        if (step == 0.) return start >= 0. && start <= extent;
        double low = -start / step, high = (extent - start) / step;
        if (low > high) std::swap(low, high);
        enter = std::max(enter, low);
        leave = std::min(leave, high);
        return enter <= leave;
    };
    if (clip(a.x(), delta.x(), color.width()) && clip(a.y(), delta.y(), color.height()))
        (selected ? selectedLines : wireLines).append(QLineF(a + enter * delta, a + leave * delta));
}

void EditorView::triangle(Vertex a, Vertex b, Vertex c, const Surface &s) const {
    if (std::min({a.view.z(), b.view.z(), c.view.z()}) >= camera.nearDepth) {
        raster(a, b, c, s, {});
        return;
    }
    Vertex clipped[4], previous = c;
    bool incoming[4]; // True if the edge ending here belonged to the original triangle.
    int count = 0;
    for (auto v : {a, b, c}) {
        if ((previous.view.z() >= camera.nearDepth) != (v.view.z() >= camera.nearDepth)) {
            const float t = (camera.nearDepth - previous.view.z()) / (v.view.z() - previous.view.z());
            incoming[count] = previous.view.z() >= camera.nearDepth;
            clipped[count++] = {previous.view + (v.view - previous.view) * t,
                                previous.uv + (v.uv - previous.uv) * t};
        }
        if (v.view.z() >= camera.nearDepth) {
            incoming[count] = true;
            clipped[count++] = v;
        }
        previous = v;
    }
    for (int i = 2; i < count; ++i)
        raster(clipped[0], clipped[i - 1], clipped[i], s,
               {i == 2 && incoming[1], incoming[i], i == count - 1 && incoming[0]});
}

void EditorView::raster(Vertex a, Vertex b, Vertex c, const Surface &s, FaceEdges edges) const {
    const QPointF p = camera.project(a.view), ab = camera.project(b.view) - p,
                  ac = camera.project(c.view) - p;
    const bool wire = shading == ViewportShading::Wireframe;
    if (wire) {
        if (edges.ab) wireEdge(p, p + ab, s.selected);
        if (edges.bc) wireEdge(p + ab, p + ac, s.selected);
        if (edges.ca) wireEdge(p + ac, p, s.selected);
    }
    const double area = ab.x() * ac.y() - ab.y() * ac.x();
    if (std::abs(area) < 1e-7)
        return;
    auto bounds = [](double base, double u, double v, int extent) {
        // A face between pixel centers touches no samples. Include the same
        // barycentric tolerance as the coverage test on long, thin faces.
        const double margin = std::min(.499999, 3e-7 * (std::abs(u) + std::abs(v)) + 1e-9);
        return std::pair<int, int>{
            int(std::clamp(std::ceil(base + std::min({0., u, v}) - .5 - margin), 0., double(extent))),
            int(std::clamp(std::floor(base + std::max({0., u, v}) - .5 + margin) + 1, 0., double(extent)))};
    };
    const auto [left, right] = bounds(p.x(), ab.x(), ac.x(), color.width());
    const auto [top, bottom] = bounds(p.y(), ab.y(), ac.y(), color.height());
    if (left >= right || top >= bottom) return;
    const bool outline = shading == ViewportShading::TexturedEdges && !s.shadow;
    // Screen-space barycentric weights give a constant-width ink line inside a visible face.
    double edgeA = -1., edgeB = -1., edgeC = -1.;
    if (outline) {
        const double width = .8 / std::abs(area);
        if (edges.bc) edgeA = width * std::hypot(ab.x()-ac.x(), ab.y()-ac.y());
        if (edges.ca) edgeB = width * std::hypot(ac.x(), ac.y());
        if (edges.ab) edgeC = width * std::hypot(ab.x(), ab.y());
    }
    const float az = a.view.z(), bz = b.view.z(), cz = c.view.z();
    if (gpuFrame) {
        const int flags = int(s.shadow) | (int(s.receiverShadow) << 1) | (int(s.sprite != nullptr) << 2) |
            (int(shading == ViewportShading::Solid) << 3) | (int(s.selected) << 4) | (int(wire) << 5);
        const int texture = gpuFrame->textureOffset(s.texture, s.sprite, s.width, s.height);
        gpuFrame->append({{p.x(),p.y(),ab.x(),ab.y()},
                          {ac.x(),ac.y(),area,edgeA},
                          {az,bz,cz,float(edgeB)},
                          {float(a.uv.x()),float(a.uv.y()),float(b.uv.x()),float(b.uv.y())},
                          {float(c.uv.x()),float(c.uv.y()),float(edgeC),0},
                          {qint32(s.tint),s.object,texture,flags}, {s.width,s.height,0,0}, {left,top,right,bottom}},
                         left, top, right, bottom);
        return;
    }
    for (int y = top; y < bottom; ++y) {
        auto *row = reinterpret_cast<QRgb *>(color.scanLine(y));
        const int base = y * color.width();
        for (int x = left; x < right; ++x) {
            const double dx = x + .5 - p.x(), dy = y + .5 - p.y();
            double wb = (dx * ac.y() - dy * ac.x()) / area, wc = (ab.x() * dy - ab.y() * dx) / area,
                   wa = 1 - wb - wc;
            if (std::min({wa, wb, wc}) < -1e-7)
                continue;
            const bool edgePixel = outline && (wa <= edgeA || wb <= edgeB || wc <= edgeC);
            float depth;
            if (camera.orthographic)
                depth = wa * az + wb * bz + wc * cz;
            else {
                wa /= az;
                wb /= bz;
                wc /= cz;
                depth = 1 / (wa + wb + wc);
                wa *= depth;
                wb *= depth;
                wc *= depth;
            }
            const int i = base + x;
            if (s.shadow) {
                if (s.receiverShadow) {
                    if (ids[i] != s.object || shadedPixels.testBit(i)) continue;
                    if (s.object >= 0 && std::abs(depth-depths[i]) > .0001f*std::max(1.f, std::abs(depth))) continue;
                }
                if (depth <= depths[i] + .0001f * std::max(1.f, depth)) {
                    row[x] = qRgb(qRed(row[x]) * 2 / 3, qGreen(row[x]) * 2 / 3, qBlue(row[x]) * 2 / 3);
                    if (s.receiverShadow) shadedPixels.setBit(i);
                }
                continue;
            }
            if (depth >= depths[i])
                continue;
            QRgb rgb = s.tint;
            if (s.texture || s.sprite) {
                const QPointF uv = a.uv * wa + b.uv * wb + c.uv * wc;
                const int texel = std::clamp(int(uv.y() * s.height), 0, int(s.height) - 1) * s.width +
                                  std::clamp(int(uv.x() * s.width), 0, int(s.width) - 1);
                if (s.sprite) {
                    const auto *mask = s.sprite + s.width * s.height;
                    if (!(mask[texel / 8] & (128 >> (texel % 8))))
                        continue;
                    if (shading != ViewportShading::Solid) {
                        const quint8 v = s.sprite[texel];
                        rgb = qRgb((v >> 5) * 255 / 7, ((v >> 2) & 7) * 255 / 7, (v & 3) * 85);
                    }
                } else {
                    const QRgb tex = rgb565(s.texture[texel]);
                    rgb = qRgb(qRed(tex) * qRed(rgb) / 255, qGreen(tex) * qGreen(rgb) / 255,
                               qBlue(tex) * qBlue(rgb) / 255);
                }
            }
            if (s.selected)
                rgb = qRgb((3 * qRed(rgb) + 255) / 4, (3 * qGreen(rgb) + 214) / 4, (3 * qBlue(rgb) + 90) / 4);
            if (!wire)
                row[x] = edgePixel ? (s.selected ? qRgb(255,215,112) : qRgb(34,42,45)) : rgb;
            ids[i] = s.object;
            depths[i] = depth;
        }
    }
}

void EditorView::mesh(int index, const Sprite3D &sprite) {
    Surface s;
    s.object = index;
    s.selected = selection.contains(index);
    const quint16 *texture = nullptr;
    if (shading != ViewportShading::Solid && shading != ViewportShading::Wireframe)
        sprite.getTexture(texture, s.width, s.height);
    for (int i = 0; i < sprite.getTriangleCount(); ++i) {
        Triangle3D face;
        const bool visible = playCamera
            ? sprite.getTransformedTriangle(i, Vector(camera.eye.x(), camera.eye.z()), face, camera.eye.y())
            : sprite.getWorldTriangle(i, face);
        if (!visible)
            continue;
        float uv[6]{};
        s.texture = texture && sprite.getTriangleUVs(i, uv) ? texture : nullptr;
        drawFace({face.x1, face.y1, face.z1}, {face.x2, face.y2, face.z2}, {face.x3, face.y3, face.z3},
                   uv, face.color, s);
    }
}
void EditorView::drawFace(QVector3D a, QVector3D b, QVector3D c, const float *uv, quint16 color, Surface &s) {
    s.tint = rgb565(color);
    if (shading == ViewportShading::Solid) {
        const QVector3D normal = QVector3D::normal(b - a, c - a);
        const float light = .52f + .46f * std::abs(QVector3D::dotProduct(normal, {-.36f,.80f,.48f}));
        s.tint = qRgb(int(203*light), int(207*light), int(208*light));
    }
    triangle({camera.toView(a), {uv[0], uv[1]}}, {camera.toView(b), {uv[2], uv[3]}},
             {camera.toView(c), {uv[4], uv[5]}}, s);
}

void EditorView::beginLayout(const EditorCamera &view, ViewportShading mode) {
    camera = view;
    shading = mode;
    if (color.size() != view.size) color = QImage(view.size, QImage::Format_ARGB32_Premultiplied);
    color.fill(Qt::transparent);
    ids.fill(-1, color.width() * color.height());
    depths.fill(std::numeric_limits<float>::infinity(), ids.size());
}

void EditorView::beginAsset(const EditorCamera &view, ViewportShading mode, float gridUnit) {
    beginLayout(view, mode);
    if (gridUnit <= 0) return;
    // Use scene grid units at the asset's scale. The construction plane must
    // never obscure or intercept picks on geometry below the origin.
    camera.eye /= gridUnit;
    camera.nearDepth /= gridUnit;
    if (camera.orthographic) camera.span /= gridUnit;
    grid(true);
    camera = view;
    depths.fill(std::numeric_limits<float>::infinity());
}

void EditorView::assetFace(int id, QVector3D a, QVector3D b, QVector3D c, const float *uv,
                           quint16 color, const QImage &texture, bool selected) {
    Surface surface;
    surface.object = id;
    surface.selected = selected;
    if (!texture.isNull() && shading != ViewportShading::Solid && shading != ViewportShading::Wireframe) {
        surface.texture = reinterpret_cast<const quint16 *>(texture.constBits());
        surface.width = texture.width();
        surface.height = texture.height();
    }
    drawFace(a, b, c, uv, color, surface);
}

void EditorView::layoutMesh(int index, const Object &object, const Asset &asset, bool selected) {
    Surface surface;
    surface.object = index;
    surface.selected = selected;
    if (!asset.texture.isEmpty() && shading != ViewportShading::Solid && shading != ViewportShading::Wireframe) {
        surface.texture = reinterpret_cast<const quint16 *>(asset.texture.constData());
        surface.width = asset.textureWidth();
        surface.height = asset.textureHeight();
    }
    const pico_studio::v3::Tilt tilt(object.rotationX, object.rotationZ, object.axisScale());
    const float yaw = qDegreesToRadians(object.angle);
    const float cs = std::cos(yaw), sn = std::sin(yaw);
    auto world = [&](const float *v) -> QVector3D {
        const Vector p = tilt.vertex(v);
        return {float(object.position.x()) + cs*p.x - sn*p.z, float(object.height) + p.y,
                float(object.position.y()) + sn*p.x + cs*p.z};
    };
    const auto faces=object.terrain ? object.terrain->faces() : asset.faces;
    for (int i = 0; i < faces.size(); ++i) {
        const auto &f = faces[i];
        float uv[6]{};
        if (surface.texture) std::memcpy(uv, asset.uv.constData() + i*sizeof(uv), sizeof(uv));
        drawFace(world(f.v), world(f.v+3), world(f.v+6), uv, f.color, surface);
    }
}
void EditorView::billboard(int index, const Object &o, const Asset &asset) {
    const float half = asset.worldHeight * o.scale[1] * .5;
    const QVector3D center(o.position.x(), o.height + half, o.position.y());
    const auto toward = camera.orthographic ? -camera.forward : camera.eye - center;
    const auto *entity = static_cast<const pico_studio::SceneBillboard *>(getEntity(index));
    Surface s;
    s.object = index;
    s.selected = selection.contains(index);
    s.width = s.height = asset.resolution;
    if (shading == ViewportShading::Solid) s.tint = qRgb(182,186,188);
    const float azimuth = std::atan2(toward.z(), toward.x());
    const float halfWidth = entity->widthFor(azimuth) * .5f;
    s.sprite = entity->frameFor(azimuth, o.angle);
    const auto v = camera.toView(center);
    Vertex a{v + QVector3D(-halfWidth, half, 0), {0, 0}}, b{v + QVector3D(halfWidth, half, 0), {1, 0}},
        c{v + QVector3D(halfWidth, -half, 0), {1, 1}}, d{v + QVector3D(-halfWidth, -half, 0), {0, 1}};
    triangle(a, b, c, s);
    triangle(a, c, d, s);
}
bool EditorView::roadTriangle(Game *game, const Sprite3D &mesh, int index, Triangle3D &face) const {
    return playCamera ? ShadowLevel::roadTriangle(game, mesh, index, face) : mesh.getWorldTriangle(index, face);
}
void EditorView::paint(Game *, Polygon &p) const {
    Surface s;
    s.shadow = true;
    for (int i = 2; i < p.n; ++i)
        triangle({camera.toView(point(p.p[0])), {}}, {camera.toView(point(p.p[i - 1])), {}},
                 {camera.toView(point(p.p[i])), {}}, s);
}
int EditorView::pick(QPoint p) const {
    return color.rect().contains(p) ? ids[p.y() * color.width() + p.x()] : -1;
}
float EditorView::depthAt(QPoint p) const {
    return pick(p) >= 0 ? depths[p.y() * color.width() + p.x()] : std::numeric_limits<float>::infinity();
}
void EditorView::update(Game *game) {
    // Preview entities are authored scenery. The walking controller tests its own footprint.
    // Keep engine transforms current without testing every pair of static props for collisions.
    for (int i = 0; i < getEntityCount(); ++i)
        getEntity(i)->update(game);
}

void EditorView::prepareRoomShadows(const Scene &scene, const Library &library) {
    shadowsDirty = false;
    roomShadows.clear();
    useRoomShadows = std::all_of(scene.objects.cbegin(), scene.objects.cend(), [&](const Object &object) {
        return object.terrain || library.constFind(object.asset)->roomMesh();
    });
    if (!useRoomShadows) return;
    QVector<PlayFace> faces;
    QVector<int> owners;
    for (int i = 0; i < scene.objects.size(); ++i) {
        if (hiddenObjects.contains(i) || scene.objects[i].terrain) continue;
        const auto *mesh = getEntity(i)->sprite_3d;
        for (int t = 0; t < mesh->getTriangleCount(); ++t) {
            Triangle3D f;
            if (!mesh->getWorldTriangle(t, f)) continue;
            faces.append({{QVector3D(f.x1,f.y1,f.z1), QVector3D(f.x2,f.y2,f.z2),
                           QVector3D(f.x3,f.y3,f.z3)}, f.color});
            owners.append(i);
        }
    }
    roomShadows = meshShadows(faces);
    for (auto &patch : roomShadows)
        if (patch.receiver >= 0) patch.receiver = owners[patch.receiver];
}

void EditorView::drawScene(Game &game, const Scene &scene, const Library &library, const EditorCamera &view,
                           const QSet<int> &selected, bool playing, bool gridVisible, ViewportShading display) {
    shading = playing ? ViewportShading::Textured : display;
    const bool shadows = scene.shadows && shading != ViewportShading::Wireframe;
    camera = view;
    selection = selected;
    playCamera = playing;
    if (color.size() != camera.size)
        color = QImage(camera.size, QImage::Format_RGB32);

    ids.fill(-1, color.width() * color.height());
    depths.fill(std::numeric_limits<float>::infinity(), ids.size());
    if (playing) {
        // PicoGTA paints the horizon and ground behind its world geometry.
        const int horizon = int(color.height() * .52f);
        const int band = 2 * color.height() / 320;
        color.fill(rgb565(scene.arena ? 0x10c5 : 0x5D9F));
        QPainter background(&color);
        background.fillRect(0, horizon, color.width(), color.height() - horizon, rgb565(scene.arena ? 0x31ec : 0xBDF7));
        background.fillRect(0, horizon - band, color.width(), band, rgb565(0x632C));
    } else {
        color.fill(QColor("#222b31"));
        grid(gridVisible);
    }
    if (GpuRaster::enabled() && GpuRaster::instance().begin(camera.size))
        gpuFrame = &GpuRaster::instance();
    if (shadows && shadowsDirty) prepareRoomShadows(scene, library);
    if (shadows && !useRoomShadows) {
        for (int i = 0; i < scene.objects.size(); ++i) {
            if (hiddenObjects.contains(i)) continue;
            const Entity &e = *getEntity(i);
            if (!scene.objects[i].terrain && !library.constFind(scene.objects[i].asset)->roadSurface())
                drawGround(&game, e, {e.aabb_min, e.aabb_max});
        }
    }
    QVector<int> visibleRoads, visibleProps;
    for (int i = 0; i < scene.objects.size(); ++i) {
        if (hiddenObjects.contains(i)) continue;
        const auto &asset = library.constFind(scene.objects[i].asset).value();
        if (asset.billboard.isEmpty()) {
            const Entity &e = *getEntity(i);
            const auto low = point(e.aabb_min), high = point(e.aabb_max);
            const auto center = camera.toView((low + high) * .5f);
            // Pad the enclosing sphere by one screen pixel for edge strokes.
            const float radius = (high - low).length() * .5f;
            const float farthest = center.z() + radius;
            const float pixel = camera.unitsPerPixel(std::max(camera.nearDepth, farthest));
            if (farthest < camera.nearDepth ||
                std::abs(center.x()) - radius > pixel * (color.width() * .5f + 1) ||
                std::abs(center.y()) - radius > pixel * (color.height() * .5f + 1)) continue;
        }
        if (asset.roadSurface()) visibleRoads.append(i);
        else visibleProps.append(i);
    }
    for (int i : visibleRoads) mesh(i, *getEntity(i)->sprite_3d);
    if (shadows)
        for (int i : visibleRoads) drawRoadShadows(&game, i);
    for (int i : visibleProps) {
        const auto &o = scene.objects[i];
        const auto &asset = library.constFind(o.asset).value();
        if (!asset.billboard.isEmpty()) billboard(i, o, asset);
        else mesh(i, *getEntity(i)->sprite_3d);
    }
    if (shadows && useRoomShadows) {
        shadedPixels.fill(false, ids.size());
        Surface shadow;
        shadow.shadow = true;
        shadow.receiverShadow = true;
        for (const auto &patch : roomShadows) {
            const auto &[a,b,c] = patch.face.points;
            shadow.object = patch.receiver;
            triangle({camera.toView(a),{}}, {camera.toView(b),{}}, {camera.toView(c),{}}, shadow);
        }
    }
    if (gpuFrame) {
        const bool complete = gpuFrame->finish(color, ids, depths, camera.orthographic);
        gpuFrame = nullptr;
        if (!complete) {
            wireLines.clear();
            selectedLines.clear();
            drawScene(game, scene, library, view, selected, playing, gridVisible, display);
            return;
        }
    }
    finishWireframe();
}

void EditorView::finishWireframe(const QColor &edgeColor) {
    if (shading == ViewportShading::Wireframe) {
        QPainter ink(&color);
        ink.setRenderHint(QPainter::Antialiasing);
        ink.setPen(QPen(edgeColor, 1));
        ink.drawLines(wireLines);
        ink.setPen(QPen(QColor("#ffcf72"), 1.5));
        ink.drawLines(selectedLines);
        wireLines.clear();
        selectedLines.clear();
    }
}

// The moving actors share the scene depth buffer. The first-person model has
// its own camera so it stays in the foreground even next to cover.
void EditorView::drawArena(const ArenaRound &round, const Library &library) {
    auto model = [&](QString key, QVector3D origin, QVector3D forward, QVector3D right, float scale) {
        Surface surface;
        surface.object=-1;
        float uv[6]{};
        for (const auto &f : library.constFind(key)->faces) {
            auto point=[&](int i) {
                return origin+(forward*f.v[i]+QVector3D(0,f.v[i+1],0)+right*f.v[i+2])*scale;
            };
            drawFace(point(0),point(3),point(6),uv,f.color,surface);
        }
    };
    for (const auto &r : round.rivals) {
        if (!r.hp || !r.visible) continue;
        QVector3D base(r.position.x(),r.height,r.position.y());
        auto aim=camera.eye-base; aim.setY(0); aim.normalize();
        QVector3D side(-aim.z(),0,aim.x());
        model("humanoid",base,-side,aim,r.scale);
        model("pulse-pistol",base+(QVector3D(0,1.08,0)+side*.29+aim*.32)*r.scale,aim,side,.67*r.scale);
    }
    const auto saved=camera;
    camera.eye={}; camera.forward={1,0,0}; camera.right={0,0,1}; camera.up={0,1,0};
    depths.fill(std::numeric_limits<float>::infinity());
    const float flash=round.cooldown>.10 ? .035f : 0.f;
    model("pulse-pistol",{.86f-flash,-.277f+flash,.203f},camera.forward,camera.right,1);
    camera=saved;
}
