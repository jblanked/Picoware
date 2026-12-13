#include "play_collision.hpp"
#include "scene_shadows.hpp"
#include <QPainterPath>
#include <algorithm>

bool addSceneObject(pico_studio::ShadowLevel &level, const Object &obj, const Asset &asset) {
    if (!asset.billboard.isEmpty()) {
        if (!pico_studio::addBillboard(level, "Billboard", asset.frames(), obj.position.x(),
                                      obj.position.y(), obj.height, obj.angle, 1, {}, obj.axisScale()))
            return false;
        level.markBillboard(level.getEntity(level.getEntityCount()-1), pico_studio::SceneBillboard::sunMask);
        return true;
    }
    const auto faces=obj.terrain ? obj.terrain->faces() : asset.faces;
    if (!pico_studio::v3::addMesh(level, "Object", faces.constData(), faces.size(),
                                  obj.position.x(), obj.position.y(), obj.angle, 1,
                                  obj.height, obj.rotationX, obj.rotationZ, {}, obj.axisScale()))
        return false;
    if (asset.roadSurface()) level.markRoad(level.getEntity(level.getEntityCount()-1));
    return true;
}

namespace {
constexpr double playerRadius = .22;

bool touchesFootprint(QPointF center, const Triangle3D &face) {
    const QPointF corners[] = {{face.x1, face.z1}, {face.x2, face.z2}, {face.x3, face.z3}};
    bool positive = false, negative = false;
    for (int i = 0; i < 3; ++i) {
        const QPointF edge = corners[(i + 1) % 3] - corners[i];
        const QPointF offset = center - corners[i];
        const double side = edge.x() * offset.y() - edge.y() * offset.x();
        positive |= side > 0;
        negative |= side < 0;
        const double lengthSquared = QPointF::dotProduct(edge, edge);
        const double t = lengthSquared ? std::clamp(QPointF::dotProduct(offset, edge) / lengthSquared, 0., 1.) : 0.;
        const QPointF toEdge = offset - t * edge;
        if (QPointF::dotProduct(toEdge, toEdge) <= playerRadius * playerRadius) return true;
    }
    // A vertical face projects to a segment. Only the edge test can hit it.
    return positive != negative;
}
}

std::optional<int> playerBlocker(const Scene &room, const Library &library,
                                 const pico_studio::ShadowLevel &level, QPointF p,
                                 const QSet<QString> &completed) {
    const double ground = std::max<double>(room.ground(p), level.roadHeight(p.x(), p.y()));
    for (int i = 0; i < level.getEntityCount(); ++i) {
        const auto &obj = room.objects.at(i);
        if ((room.arena && obj.asset=="humanoid") || obj.event.trigger=="touch" || (obj.event.remove && completed.contains(obj.event.id))) continue;
        const auto &asset = library.constFind(obj.asset).value();
        if (obj.terrain || asset.roadSurface() || asset.blankBillboard) continue;
        const auto *ent = level.getEntity(i);
        if (ent->aabb_max.y <= ground || ent->aabb_min.y >= ground + 1.4 ||
            p.x() < ent->aabb_min.x - playerRadius || p.x() > ent->aabb_max.x + playerRadius ||
            p.y() < ent->aabb_min.z - playerRadius || p.y() > ent->aabb_max.z + playerRadius)
            continue;
        if (!asset.billboard.isEmpty()) {
            QTransform transform;
            transform.translate(obj.position.x(), obj.position.y());
            transform.rotate(obj.angle);
            QPainterPath outline, player;
            outline.addEllipse(QPointF(), asset.worldHeight * obj.scale[0] / 2,
                               asset.worldHeight * obj.scale[2] / 2);
            player.addEllipse(p, playerRadius, playerRadius);
            if (transform.map(outline).intersects(player)) return i;
        } else {
            for (int t = 0; t < ent->sprite_3d->getTriangleCount(); ++t) {
                Triangle3D face;
                if (ent->sprite_3d->getWorldTriangle(t, face) && touchesFootprint(p, face)) return i;
            }
        }
    }
    return {};
}

QString playerStartError(const Scene &room, const Library &library, const QSet<QString> &completed) {
    // Use the preview's transformed geometry and road heights without changing its camera or selection.
    Game game("Start check", Vector(2*worldRadius, 2*worldRadius), nullptr);
    pico_studio::ShadowLevel level("Scene", game.size, &game);
    for (const auto &obj : room.objects) {
        const auto asset = library.constFind(obj.asset);
        if (asset == library.cend()) return "Missing asset " + obj.asset;
        if (!addSceneObject(level, obj, *asset))
            return QString("Could not check object %1 (%2).").arg(level.getEntityCount()+1).arg(asset->name);
    }
    const auto blocker = playerBlocker(room, library, level, room.spawn, completed);
    if (!blocker) return {};
    return QString("Player start overlaps object %1 (%2). Move Player start or the object.")
        .arg(*blocker + 1).arg(library.constFind(room.objects.at(*blocker).asset)->name);
}
