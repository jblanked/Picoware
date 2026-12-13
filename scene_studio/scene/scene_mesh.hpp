// Shared by the desktop preview and exported scene headers.
#ifndef PICO_STUDIO_SCENE_MESH_V3_HPP
#define PICO_STUDIO_SCENE_MESH_V3_HPP
#include "engine/game.hpp"
#include "engine/entity.hpp"

namespace pico_studio {
namespace v3 {
struct Face {
    float v[9];
    uint16_t color;
};

// The engine applies yaw to the sprite. Apply roll then pitch to vertices
// from the source asset so repeated edits never accumulate mesh distortion.
struct Tilt {
    float cx, sx, cz, sz;
    Vector scale;
    Tilt(float pitch, float roll, Vector axisScale = Vector(1,1,1))
        : cx(cosf(pitch * 0.01745329252f)), sx(sinf(pitch * 0.01745329252f)),
          cz(cosf(roll * 0.01745329252f)), sz(sinf(roll * 0.01745329252f)), scale(axisScale) {}
    Vector vertex(const float *v) const {
        const float x = scale.x * v[0], y = scale.y * v[1], z = scale.z * v[2];
        const float rolledY = sz * x + cz * y;
        return Vector(cz*x - sz*y, cx*rolledY - sx*z, sx*rolledY + cx*z);
    }
};

inline void setTransform(Entity &entity, float x, float z, float degrees, float scale,
                         float height) {
    entity.position_set(x, z, height);
    entity.set3DSpriteRotation(degrees * 0.01745329252f);
    entity.set3DSpriteScale(scale);
    entity.updateAABB();
}

inline bool addMesh(Level &level, const char *name, const Face *faces, unsigned count, float x,
                    float z, float degrees, float scale, float height, float pitch, float roll,
                    CallbackEntityDrawGame render = {}, Vector axisScale = Vector(1,1,1)) {
    if (!count || count > ENGINE_MAX_TRIANGLES_PER_SPRITE)
        return false;
    auto *entity = ENGINE_MEM_NEW Entity(name, ENTITY_3D_SPRITE, Vector(x, z), Vector(), nullptr,
                                         nullptr, nullptr, {}, {}, {}, render);
    if (!entity)
        return false;
    entity->sprite_3d_type = SPRITE_3D_CUSTOM;
    entity->sprite_3d = ENGINE_MEM_NEW Sprite3D();
    // Reserve once so adding faces doesn't repeatedly allocate and copy the mesh in PSRAM.
    if (!entity->sprite_3d || !entity->sprite_3d->reserveTriangles(count)) {
        ENGINE_MEM_DELETE entity;
        return false;
    }
    const Tilt tilt(pitch, roll, axisScale);
    for (unsigned i = 0; i < count; ++i) {
        const float *v = faces[i].v;
        const Vector a = tilt.vertex(v), b = tilt.vertex(v + 3), c = tilt.vertex(v + 6);
        if (!entity->sprite_3d->addTriangle(a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z,
                                            faces[i].color, false)) {
            ENGINE_MEM_DELETE entity;
            return false;
        }
    }
    setTransform(*entity, x, z, degrees, scale, height);
    const int previous = level.getEntityCount();
    level.entity_add(entity);
    if (level.getEntityCount() == previous) {
        ENGINE_MEM_DELETE entity;
        return false;
    }
    return true;
}

inline void setView(Camera &camera, float x, float z, float heading, float eyeHeight = 1.4f) {
    const float a = heading * 0.01745329252f;
    // With no external player entity this engine mode uses the camera's own
    // pose and sorts sprites back-to-front.
    camera.perspective = CAMERA_THIRD_PERSON;
    camera.position = Vector(x, z);
    camera.direction = Vector(cosf(a), sinf(a));
    camera.height = eyeHeight;
}
} // namespace v3
} // namespace pico_studio
#endif
