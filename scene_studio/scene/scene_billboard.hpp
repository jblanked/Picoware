// Runtime helper embedded in exported scenes that contain PWBB billboards.
#ifndef PICO_STUDIO_SCENE_BILLBOARD_HPP
#define PICO_STUDIO_SCENE_BILLBOARD_HPP
#include "engine/game.hpp"
#include "engine/entity.hpp"
#include <math.h>

namespace pico_studio {
struct BillboardFrames {
    const uint8_t *payload; // pose-major, then direction; RGB332 followed by an MSB-first mask
    unsigned side, directions, poses;
    float height, fps;
    bool loop;
    float viewZeroDegrees = 0;
};

class SceneBillboard : public Entity {
  public:
    SceneBillboard(const char *name, BillboardFrames frames, CallbackEntityDrawGame identify)
        : Entity(name, ENTITY_3D_SPRITE, Vector(), Vector(), nullptr, nullptr, nullptr,
                 {}, {}, {}, identify), frames(frames) {}

    void place(float x, float z, float elevation, float yaw, float scale, Vector axisScale = Vector(1,1,1)) {
        position_set(x, z, elevation);
        facing = worldFacing = yaw;
        extent = frames.height * scale;
        stretch = axisScale;
        const float halfX = widthFor(1.570796327f) / 2, halfZ = widthFor(0) / 2;
        aabb_min = Vector(x - halfX, elevation, z - halfZ);
        aabb_max = Vector(x + halfX, elevation + extent*stretch.y, z + halfZ);
        aabb_dirty = false;
    }
    float widthFor(float azimuth) const {
        const float local = azimuth - worldFacing * 0.01745329252f;
        const float x = stretch.x * sinf(local), z = stretch.z * cosf(local);
        return extent * sqrtf(x*x + z*z);
    }
    static const uint8_t *sunMask(const Entity &entity, float radians, unsigned &side, float &width) {
        const auto &b = static_cast<const SceneBillboard &>(entity);
        width = b.widthFor(radians);
        side = b.frames.side;
        return b.frameFor(radians, b.worldFacing) + side*side;
    }
    void setTime(float seconds) {
        const float position = fmaxf(seconds, 0) * frames.fps;
        const float frame = floorf(position);
        fraction = position - frame;
        pose = unsigned(frames.loop ? fmodf(frame, frames.poses) : fminf(frame, frames.poses - 1));
    }
    // Advance at most once per draw, as in the SD player. Sampling absolute
    // time at half the requested FPS can otherwise freeze a two-pose loop.
    void advanceTime(float seconds) {
        if (frames.poses < 2 || (!frames.loop && pose + 1 == frames.poses)) return;
        fraction += seconds * frames.fps;
        if (fraction < 1) return;
        fraction -= floorf(fraction);
        pose = (pose + 1) % frames.poses;
    }
    void render(Draw *draw, Game *game) override {
        Entity::render(draw, game);
        const auto &cam = *game->getCamera();
        const float dx = position.x - cam.position.x, dz = position.y - cam.position.y;
        const float depth = dx * cam.direction.x + dz * cam.direction.y;
        if (depth <= 0.1f)
            return;
        const Vector screen = draw->getDisplaySize();
        const float unit = screen.y / depth;
        const float azimuth = atan2f(-dz, -dx);
        const float width = widthFor(azimuth) * unit, height = extent * stretch.y * unit;
        const float left = screen.x / 2 + (dz * cam.direction.x - dx * cam.direction.y) * unit - width / 2;
        const float top = screen.y / 2 - (position.z + extent*stretch.y - cam.height) * unit;
        if (width < 1 || height < 1 || width > 65535 || height > 65535 || left >= screen.x || top >= screen.y ||
            left + width <= 0 || top + height <= 0 || left < -32768 || top < -32768)
            return;
        const uint8_t *frame = frameFor(azimuth, facing);
        draw->imageMasked(lroundf(left), lroundf(top), lroundf(width), lroundf(height),
                          frames.side, frames.side, frame, frame + frames.side * frames.side);
    }
    const uint8_t *frameFor(float azimuth, float yaw) const {
        const float angle = azimuth - (yaw + frames.viewZeroDegrees) * 0.01745329252f;
        const int views = int(frames.directions);
        const int direction = (int(floorf(angle * views / 6.28318530718f + 0.5f)) % views + views) % views;
        const unsigned pixels = frames.side * frames.side;
        const unsigned stride = pixels + (pixels + 7) / 8;
        return frames.payload + (pose * views + direction) * stride;
    }
  private:
    BillboardFrames frames;
    unsigned pose = 0;
    float fraction = 0;
    Vector stretch{1,1,1};
    float facing = 0, worldFacing = 0, extent = 1;
};

inline bool addBillboard(Level &level, const char *name, BillboardFrames frames, float x, float z,
                         float elevation, float yaw, float scale, CallbackEntityDrawGame identify = {}, Vector axisScale = Vector(1,1,1)) {
    auto *entity = ENGINE_MEM_NEW SceneBillboard(name, frames, identify);
    if (!entity)
        return false;
    entity->place(x, z, elevation, yaw, scale, axisScale);
    const int count = level.getEntityCount();
    level.entity_add(entity);
    if (level.getEntityCount() == count) {
        ENGINE_MEM_DELETE entity;
        return false;
    }
    return true;
}
}
#endif
