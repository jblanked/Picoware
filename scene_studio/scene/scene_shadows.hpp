// Ground and road shadow pass shared by Scene Studio and exported levels.
#ifndef PICO_STUDIO_SCENE_SHADOWS_HPP
#define PICO_STUDIO_SCENE_SHADOWS_HPP
#include "engine/game.hpp"
#include "engine/entity.hpp"
#include <math.h>
#include <string.h>
#include <unordered_set>
#include <vector>

namespace pico_studio {
struct ShadowBox {
    Vector low, high;
};

class ShadowLevel : public Level {
  public:
    using Level::Level;
    bool shadowsEnabled = true;
    void markRoad(Entity *entity) {
        if (entity) roads.insert(entity);
    }
    using MaskFn = const uint8_t *(*)(const Entity &, float, unsigned &, float &);
    void markBillboard(Entity *entity, MaskFn provider) {
        if (entity) {
            billboards.insert(entity);
            maskProvider = provider;
        }
    }

    // Sample the transformed road triangles, including sloped banks and sidewalks.
    float roadHeight(float x, float z) const {
        float height = 0;
        for (int i = 0; i < getEntityCount(); ++i) {
            const Entity *road = getEntity(i);
            if (!isRoad(road) || !road->is_visible || !road->is_active || !road->sprite_3d ||
                x < road->aabb_min.x || x > road->aabb_max.x ||
                z < road->aabb_min.z || z > road->aabb_max.z) continue;
            for (int t = 0; t < road->sprite_3d->getTriangleCount(); ++t) {
                Triangle3D f;
                if (!road->sprite_3d->getWorldTriangle(t, f)) continue;
                const float ax = f.x2-f.x1, az = f.z2-f.z1, bx = f.x3-f.x1, bz = f.z3-f.z1;
                const float det = ax*bz-az*bx;
                if (fabsf(det) < 1e-7f) continue;
                const float u = ((x-f.x1)*bz-(z-f.z1)*bx)/det;
                const float v = (ax*(z-f.z1)-az*(x-f.x1))/det;
                if (u >= -1e-5f && v >= -1e-5f && u+v <= 1.00001f)
                    height = fmaxf(height, f.y1+u*(f.y2-f.y1)+v*(f.y3-f.y1));
            }
        }
        return height;
    }
    void render(Game *game, bool clamp = false) override {
        if (!shadowsEnabled && roads.empty()) {
            Level::render(game, clamp);
            return;
        }
        const bool clear = isClearAllowed();
        if (clear)
            game->draw->fillScreen(game->bg_color);
        setClearAllowed(false);
        const Camera &camera = *game->getCamera();
        visibleRoads.clear();
        for (int i = 0; i < getEntityCount(); ++i) {
            auto *entity = getEntity(i);
            if (!entity->is_active || !entity->is_visible)
                continue;
            if (entity->has3DSprite()) {
                entity->update3DSpritePosition();
                if (entity->aabb_dirty)
                    entity->updateAABB();
            }
            if (isRoad(entity)) {
                // Furthest road first, including its shadowed surface.
                int j = static_cast<int>(visibleRoads.size());
                visibleRoads.push_back(i);
                while (j > 0 && depth(*getEntity(visibleRoads[j-1]), camera) < depth(*entity, camera)) {
                    visibleRoads[j] = visibleRoads[j-1];
                    --j;
                }
                visibleRoads[j] = i;
            } else if (shadowsEnabled) {
                drawGround(game, *entity, bounds(i));
            }
        }
        for (int index : visibleRoads) {
            Entity &road = *getEntity(index);
            road.render(game->draw, game);
            // PicoGTA clips long road triangles against every viewport edge.
            render3DSprite(road.sprite_3d, game->draw, camera.position, camera.direction, camera.height, false);
            if (shadowsEnabled)
                drawRoadShadows(game, index);
            road.is_visible = false;
        }
        Level::render(game, clamp);
        for (int index : visibleRoads) getEntity(index)->is_visible = true;
        setClearAllowed(clear);
        if (clear)
            game->draw->swap();
    }

  private:
    // PicoGTA's initial sunlight direction is (-0.35, 1, -0.5).
    static constexpr float dx = 0.35f, dz = 0.5f;
    std::unordered_set<const Entity *> roads, billboards;
    std::vector<int> visibleRoads;
    mutable std::vector<int> candidates;
    MaskFn maskProvider = nullptr;
    bool isRoad(const Entity *entity) const { return roads.count(entity) != 0; }
    static float depth(const Entity &e, const Camera &c) {
        return (e.position.x - c.position.x)*c.direction.x + (e.position.y - c.position.y)*c.direction.y;
    }
    ShadowBox bounds(int index) const {
        const auto *e = getEntity(index);
        return {e->aabb_min, e->aabb_max};
    }
    // A convex triangle gains at most one vertex per clip plane (9 box and
    // 5 frustum planes). The ground hexagon only needs the frustum planes.
  protected:
    struct Polygon {
        Vector p[24];
        int n = 0;
        template<class Distance> void clip(Distance distance) {
            if (!n) return;
            Vector output[24];
            int count = 0;
            Vector a = p[n-1];
            float da = distance(a);
            for (int i = 0; i < n; ++i) {
                const Vector b = p[i];
                const float db = distance(b);
                if ((da < 0 && db > 0) || (da > 0 && db < 0)) {
                    const float t = da / (da-db);
                    output[count++] = Vector(a.x+t*(b.x-a.x), a.y+t*(b.y-a.y), a.z+t*(b.z-a.z));
                }
                if (db >= 0) output[count++] = b;
                a = b;
                da = db;
            }
            n = count;
            for (int i = 0; i < n; ++i) p[i] = output[i];
        }
    };
    virtual void paint(Game *game, Polygon &poly) const {
        if (poly.n < 3) return;
        const auto &cam = *game->getCamera();
        const Vector screen = game->draw->getDisplaySize();
        for (int i = 0; i < poly.n; ++i) {
            const Vector v = poly.p[i];
            const float x = v.x-cam.position.x, z = v.z-cam.position.y;
            poly.p[i] = Vector(z*cam.direction.x-x*cam.direction.y, v.y-cam.height,
                               x*cam.direction.x+z*cam.direction.y);
        }
        const float cx = screen.x/2, cy = screen.y/2;
        poly.clip([](Vector v){ return v.z-0.1f; });
        poly.clip([&](Vector v){ return cx*v.z+screen.y*v.x; });
        poly.clip([&](Vector v){ return (screen.x-1-cx)*v.z-screen.y*v.x; });
        poly.clip([&](Vector v){ return cy*v.z-screen.y*v.y; });
        poly.clip([&](Vector v){ return (screen.y-1-cy)*v.z+screen.y*v.y; });
        if (poly.n < 3) return;
        uint16_t x[24], y[24];
        for (int i = 0; i < poly.n; ++i) {
            const Vector v = poly.p[i];
            x[i] = uint16_t(lroundf(fminf(screen.x-1, fmaxf(0, cx+screen.y*v.x/v.z))));
            y[i] = uint16_t(lroundf(fminf(screen.y-1, fmaxf(0, cy-screen.y*v.y/v.z))));
        }
        game->draw->fillPolygonAlpha(x, y, poly.n, 0x1082, 112);
    }
    void shade(Game *game, Polygon &poly, const Entity &caster, const ShadowBox &b) const {
        if (poly.n < 3) return;
        if (billboards.count(&caster) == 0) {
            paint(game, poly);
            return;
        }
        unsigned side = 0;
        float width = 0;
        const uint8_t *mask = maskProvider(caster, atan2f(-dz, -dx), side, width);
        const float h = b.high.y-b.low.y;
        if (h <= 0 || width <= 0 || !side) return;
        const float cx = (b.low.x+b.high.x)/2, cz = (b.low.z+b.high.z)/2;
        const float norm2 = dx*dx+dz*dz;
        const float horizontal = side / (width*sqrtf(norm2));
        auto travel = [&](Vector p){ return ((p.x-cx)*dx+(p.z-cz)*dz)/norm2; };
        auto u = [&](Vector p){ return side*0.5f + ((p.z-cz)*dx-(p.x-cx)*dz)*horizontal; };
        auto v = [&](Vector p){ return side*(b.high.y-p.y-travel(p))/h; };
        poly.clip(travel);
        if (poly.n < 3) return;
        // Project receiver points back into the sun-facing sprite. Adjacent
        // identical mask rows share one polygon per opaque horizontal run.
        for (unsigned row = 0; row < side;) {
            const uint8_t *bits = mask + row*side/8;
            unsigned end = row+1;
            while (end < side && memcmp(bits, mask+end*side/8, side/8) == 0) ++end;
            Polygon strip = poly;
            strip.clip([&](Vector p){return v(p)-row;});
            strip.clip([&](Vector p){return end-v(p);});
            if (strip.n >= 3) {
                for (unsigned col = 0; col < side;) {
                    if (!(bits[col/8] & (128 >> (col%8)))) { ++col; continue; }
                    const unsigned start = col++;
                    while (col < side && (bits[col/8] & (128 >> (col%8)))) ++col;
                    Polygon run = strip;
                    run.clip([&](Vector p){return u(p)-start;});
                    run.clip([&](Vector p){return col-u(p);});
                    paint(game, run);
                }
            }
            row = end;
        }
    }
    void drawGround(Game *game, const Entity &caster, const ShadowBox &b) const {
        if (b.high.y <= 0.001f || b.high.y <= b.low.y) return;
        const float bottom = fmaxf(0, b.low.y), top = b.high.y;
        const float x0 = b.low.x+dx*bottom, x1 = b.high.x+dx*bottom;
        const float z0 = b.low.z+dz*bottom, z1 = b.high.z+dz*bottom;
        const float sx = dx*(top-bottom), sz = dz*(top-bottom);
        Polygon poly{{{x0,0,z0},{x1,0,z0},{x1+sx,0,z0+sz},{x1+sx,0,z1+sz},
                      {x0+sx,0,z1+sz},{x0,0,z1}},6};
        shade(game, poly, caster, b);
    }
    virtual bool roadTriangle(Game *game, const Sprite3D &mesh, int index, Triangle3D &face) const {
        return mesh.getTransformedTriangle(index, game->camera->position, face, game->camera->height);
    }
    void drawRoadShadows(Game *game, int roadIndex) const {
        const auto *mesh = getEntity(roadIndex)->sprite_3d;
        const ShadowBox road = bounds(roadIndex);
        candidates.clear();
        for (int i = 0; i < getEntityCount(); ++i) {
            const Entity *caster = getEntity(i);
            if (!caster->is_visible || !caster->is_active) continue;
            const ShadowBox b = bounds(i);
            // Parallel rays preserve x + dx*y and z + dz*y.
            if (b.high.y <= road.low.y || b.high.x+dx*b.high.y < road.low.x+dx*road.low.y ||
                b.low.x+dx*b.low.y > road.high.x+dx*road.high.y ||
                b.high.z+dz*b.high.y < road.low.z+dz*road.low.y ||
                b.low.z+dz*b.low.y > road.high.z+dz*road.high.y) continue;
            if (!isRoad(caster)) candidates.push_back(i);
        }
        if (candidates.empty()) return;
        if (!mesh) return;
        for (int t = 0; t < mesh->getTriangleCount(); ++t) {
            Triangle3D face;
            if (!roadTriangle(game, *mesh, t, face))
                continue;
            Polygon surface{{{face.x1,face.y1,face.z1},{face.x2,face.y2,face.z2},{face.x3,face.y3,face.z3}},3};
            for (int candidate : candidates) {
                const ShadowBox b = bounds(candidate);
                // A surface point is shaded if its ray towards the sun enters
                // the box before it leaves it. Intersect the three slab intervals.
                Polygon p = surface;
                for (int axis = 0; axis < 3 && p.n >= 3; ++axis) {
                    const auto exit = [&](Vector v) {
                        if (axis == 0) return (v.x-b.low.x)/dx;
                        if (axis == 1) return b.high.y-v.y;
                        return (v.z-b.low.z)/dz;
                    };
                    p.clip(exit);
                    if (axis != 0) p.clip([&](Vector v){return exit(v)-(v.x-b.high.x)/dx;});
                    if (axis != 1) p.clip([&](Vector v){return exit(v)-(b.low.y-v.y);});
                    if (axis != 2) p.clip([&](Vector v){return exit(v)-(v.z-b.high.z)/dz;});
                }
                shade(game, p, *getEntity(candidate), b);
            }
        }
    }
};
}
#endif
