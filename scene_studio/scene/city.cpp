#include "document.hpp"
#include <algorithm>
#include <cmath>

using namespace pico_studio;

namespace {
struct Lot {
    QPointF offset;
    double width, depth, height;
    int facing;
    QString model;
};
Lot lotSpec(const CityPlacement &p) {
    constexpr double offsetsX[] = {-28.5, -15.5, 0, 15.5, 28.5};
    constexpr double offsetsZ[] = {-28.5, -9.5, 9.5, 28.5};
    const double x = offsetsX[p.index / 4], z = offsetsZ[p.index % 4];
    const uint32_t hash = cityCellHash(p.col, p.row, p.index + 2);
    const int type = (hash >> 12) % 3;
    const double width = type == 1 ? 7 : 9 + (hash >> 4) % 5;
    const double depth = type == 1 ? 7 : 9 + (hash >> 7) % 5;
    const double height = type == 1 ? 2.5 : type == 2 ? 10 + (hash >> 10) % 6 : 3.2 + ((hash >> 10) % 5)*0.9;
    const bool facesX = std::abs(x) > std::abs(z) ||
        (std::abs(x) == 28.5 && std::abs(z) == 28.5 && ((hash >> 20) & 1));
    const int facing = facesX ? (x < 0 ? 3 : 1) : (z < 0 ? 2 : 0);
    static const char *models[] = {"house", "shop", "office", "warehouse", "garage"};
    const int commercial = (p.col*3 + p.row*5 + p.index*7) & 3;
    const int model = p.choice ? p.choice-1 : type == 1 ? 0 : type == 2 ? 2 : commercial+1;
    return {{x,z}, width, depth, height*1.5, facing, QString::fromLatin1(models[model])};
}
bool overlapsHill(const CityPlacement &lot, const CityPlacement &road) {
    if (roadShape(road) != RoadShape::Hill) return false;
    // Every lot footprint fits inside its block; only the four bordering streets can reach it.
    if (road.index == 0 ? (road.row != lot.row || (road.col != lot.col && road.col != lot.col+1))
                        : (road.col != lot.col || (road.row != lot.row && road.row != lot.row+1))) return false;
    const Lot b = lotSpec(lot);
    const QPointF center = QPointF(84*lot.col+42, 84*lot.row+42) + b.offset;
    const QPointF delta = center - QPointF(road.col*84, road.row*84);
    if (road.index == 0)
        return std::abs(delta.x()) <= 18+b.width/2 && delta.y()+b.depth/2 >= 0 && delta.y()-b.depth/2 <= 84;
    return std::abs(delta.y()) <= 18+b.depth/2 && delta.x()+b.width/2 >= 0 && delta.x()-b.width/2 <= 84;
}
}
QString cityAssetName(const CityPlacement &p) {
    if (p.kind == GridKind::Lot) return lotSpec(p).model;
    switch (roadShape(p)) {
    case RoadShape::Straight: return "road-flat-straight";
    case RoadShape::Hill: return "road-flat-hill";
    default: return "road-flat-bend";
    }
}
QString cityLabel(const CityPlacement &p) {
    if (p.kind == GridKind::Road)
        return QString("Road %1 (%2, %3)").arg(p.index == 0 ? "Z" : "X").arg(p.col).arg(p.row);
    return QString("Lot %1 (%2, %3)").arg(p.index+1).arg(p.col).arg(p.row);
}
void applyCityPlacement(Object &obj, const CityPlacement &p) {
    obj.placement = p;
    obj.height = obj.rotationX = obj.rotationZ = 0;
    obj.position = {84.*p.col, 84.*p.row};
    if (p.kind == GridKind::Road) {
        obj.position += p.index == 0 ? QPointF(0,42) : QPointF(42,0);
        obj.angle = (p.index == 0 ? 0 : 90) + (roadShape(p) == RoadShape::BendNegative ? 180 : 0);
        obj.scale = {1,1,1};
    } else {
        const Lot b = lotSpec(p);
        obj.position += QPointF(42,42) + b.offset;
        obj.angle = -90*b.facing;
        obj.scale = {b.facing%2 ? b.depth : b.width, b.height, b.facing%2 ? b.width : b.depth};
    }
}
static QString placementConflict(const Scene &scene, const CityPlacement &p, int skip, int end) {
    for (int i = 0; i < end; ++i) {
        const auto &other = scene.objects[i].placement;
        if (i == skip || !other) continue;
        if (p.sameAddress(*other)) return cityLabel(p) + " is already occupied.";
        if (p.kind == other->kind) continue;
        const auto &lot = p.kind == GridKind::Lot ? p : *other;
        const auto &road = p.kind == GridKind::Road ? p : *other;
        if (overlapsHill(lot, road)) return cityLabel(lot) + " overlaps the bank of " + cityLabel(road) + ".";
    }
    return {};
}

QString validateCity(const Scene &scene) {
    for (int i = 0; i < scene.objects.size(); ++i) {
        if (!scene.objects[i].placement) continue;
        const auto error = placementConflict(scene, *scene.objects[i].placement, -1, i);
        if (!error.isEmpty()) return error;
    }
    return {};
}

static QString applyPlacements(Scene &scene, const Library &library, const QVector<CityPlacement> &placements,
                               bool generate, int index, int &last) {
    for (const auto &placement : placements) {
        if (generate && std::any_of(scene.objects.cbegin(), scene.objects.cend(), [&](const Object &obj) {
                return obj.placement && obj.placement->sameAddress(placement);
            })) continue;
        const auto conflict = placementConflict(scene, placement, index, scene.objects.size());
        if (!conflict.isEmpty()) {
            if (generate && placement.kind == GridKind::Lot) continue;
            return conflict;
        }
        if (index < 0 && scene.objects.size() >= objectLimit)
            return QString("This placement exceeds the %1-object scene limit.").arg(objectLimit);
        const QString name = cityAssetName(placement);
        const auto asset = std::find_if(library.cbegin(), library.cend(), [&](const Asset &a) {
            return !a.mesh.isEmpty() && a.name == name;
        });
        if (asset == library.cend())
            return "Missing PicoGTA model “" + name + "”. Choose City → Import PicoGTA models and select the game's src/assets folder.";
        Object obj;
        applyCityPlacement(obj, placement);
        obj.asset = asset.key();
        if (index < 0) scene.objects.append(obj);
        else scene.objects[index] = obj;
        last = index < 0 ? scene.objects.size()-1 : index;
    }
    return {};
}

QString placeCity(Scene &scene, const Library &library, CityPlacement p, bool block, int index, int &last) {
    last = -1;
    if (!p.valid() || index < -1 || index >= scene.objects.size()) return "Invalid city placement.";
    QVector<CityPlacement> placements;
    if (block) {
        placements = {{GridKind::Road,p.col,p.row,0}, {GridKind::Road,p.col+1,p.row,0},
                      {GridKind::Road,p.col,p.row,1}, {GridKind::Road,p.col,p.row+1,1}};
        for (int i = 0; i < 20; ++i) placements.append({GridKind::Lot,p.col,p.row,i});
    } else {
        placements.append(p);
    }

    Scene updated = scene;
    const auto error = applyPlacements(updated, library, placements, block, index, last);
    if (error.isEmpty()) scene = std::move(updated);
    return error;
}

QString generateCityWorld(Scene &world, const Library &library) {
    QVector<CityPlacement> placements;
    // Lay all streets first so every lot sees the neighboring hill banks.
    for (int line = -5; line <= 5; ++line)
        for (int segment = -5; segment < 5; ++segment) {
            placements.append({GridKind::Road, line, segment, 0});
            placements.append({GridKind::Road, segment, line, 1});
        }
    for (int col = -5; col < 5; ++col)
        for (int row = -5; row < 5; ++row)
            for (int slot = 0; slot < 20; ++slot)
                placements.append({GridKind::Lot, col, row, slot});
    Scene result;
    int last = -1;
    const auto error = applyPlacements(result, library, placements, true, -1, last);
    if (error.isEmpty()) world = std::move(result);
    return error;
}
