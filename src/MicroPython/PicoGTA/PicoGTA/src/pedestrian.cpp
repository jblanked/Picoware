#include "pedestrian.hpp"
#include "game.hpp"
#include <math.h>

#ifndef PICO_GTA_WALK_FRAMES
#define PICO_GTA_WALK_FRAMES 2
#endif

PicoGTAPedestrian::PicoGTAPedestrian(PicoGTA *city, int index, const char *personName, Vector position, uint16_t color)
    : Entity(personName, ENTITY_ENEMY, position,
             Vector((index % 2) == 0 ? 0.681f : 0.726f,
                    (index % 2) == 0 ? 1.792f : 1.769f,
                    (index % 2) == 0 ? 0.649f : 0.458f),
             nullptr, nullptr, nullptr, CallbackEntityGame(), CallbackEntityGame(),
             CallbackEntityGame(), CallbackEntityDrawGame(), CallbackEntityEntityGame(),
             false, SPRITE_3D_CUSTOM, color),
      city(city),
      index(index),
      leg(0),
      turnCount(0),
      is_woman((index % 2) == 0),
      leg_dirty(false),
      walk_phase(0.0f),
      walk_phase_step(0.0f),
      leg_pivot_y(is_woman ? 0.711f : 0.627f),
      knee_pivot_y(is_woman ? 0.344f : 0.436f),
      arm_pivot_y(is_woman ? 1.36f : 1.218f),
      walk_stop_frames(0),
      leg_count(is_woman ? 8 : 4),
      arm_count(is_woman ? 6 : 4),
      collisionCooldown(0),
      sidestepping(false),
      sidestepSide(1),
      sidestepOffset(0.0f),
      outfit_id(0),
      pose_walking(false),
      pose_weight(0.0f),
      pose_stale(true),
      unit_model(nullptr),
      outfit_texture(nullptr)
{
    direction.x = 0.0f;
    direction.z = 1.0f;
    speed = 0.02f;

    const bool isWoman = (index % 2) == 0;
    const char *meshPath = isWoman
                               ? ASSETS_FOLDER "/woman.sprite3d"
                               : ASSETS_FOLDER "/man.sprite3d";
    const char *uvPath = nullptr;
    const char *texturePath = nullptr;
    const bool isCop = (index == 6 || index == 7);
    const int outfitIndex = isCop ? 0 : (isWoman ? (index / 2) % 3 : ((index - 1) / 2) % 4);
    if (isCop)
    {
        uvPath = isWoman
                     ? ASSETS_FOLDER "/woman-cop.uv"
                     : ASSETS_FOLDER "/man-cop.uv";
        texturePath = isWoman
                          ? ASSETS_FOLDER "/woman-cop.rgb565"
                          : ASSETS_FOLDER "/man-cop.rgb565";
    }
    else
        switch (outfitIndex)
        {
        case 0:
            uvPath = isWoman
                         ? ASSETS_FOLDER "/woman-summer.uv"
                         : ASSETS_FOLDER "/man-original.uv";
            texturePath = isWoman
                              ? ASSETS_FOLDER "/woman-summer.rgb565"
                              : ASSETS_FOLDER "/man-original.rgb565";
            break;
        case 1:
            uvPath = isWoman
                         ? ASSETS_FOLDER "/woman-night.uv"
                         : ASSETS_FOLDER "/man-summer.uv";
            texturePath = isWoman
                              ? ASSETS_FOLDER "/woman-night.rgb565"
                              : ASSETS_FOLDER "/man-summer.rgb565";
            break;
        case 2:
            uvPath = isWoman
                         ? ASSETS_FOLDER "/woman-sport.uv"
                         : ASSETS_FOLDER "/man-night.uv";
            texturePath = isWoman
                              ? ASSETS_FOLDER "/woman-sport.rgb565"
                              : ASSETS_FOLDER "/man-night.rgb565";
            break;
        case 3:
            uvPath = ASSETS_FOLDER "/man-sport.uv";
            texturePath = ASSETS_FOLDER "/man-sport.rgb565";
            break;
        }

    const int slot = isWoman ? 0 : 1;
    outfit_id = isCop ? (isWoman ? 7 : 8) : (isWoman ? outfitIndex : 3 + outfitIndex);
    Sprite3D *unit = city->pedestrianUnitModels[slot];
    Sprite3D *model = city->pedestrianSharedModels[slot];
    Sprite3D *texture = city->pedestrianOutfitTextures[outfit_id];
    if (!model)
    {
        unit = ENGINE_MEM_NEW Sprite3D();
        model = ENGINE_MEM_NEW Sprite3D();
        if (!unit || !model || !unit->fromPath(meshPath, false) ||
            !model->fromPath(meshPath, false) || !model->fromUVPath(uvPath))
        {
            ENGINE_MEM_DELETE unit;
            ENGINE_MEM_DELETE model;
            sprite_3d_type = SPRITE_3D_NONE;
            return;
        }
        model->setDepthSortEnabled(true);
    }
    if (!texture)
    {
        texture = ENGINE_MEM_NEW Sprite3D();
        if (!texture || !texture->fromTexturePath(texturePath, 128, 64))
        {
            ENGINE_MEM_DELETE texture;
            if (!city->pedestrianSharedModels[slot])
            {
                ENGINE_MEM_DELETE unit;
                ENGINE_MEM_DELETE model;
            }
            sprite_3d_type = SPRITE_3D_NONE;
            return;
        }
    }
    city->pedestrianUnitModels[slot] = unit;
    city->pedestrianSharedModels[slot] = model;
    city->pedestrianOutfitTextures[outfit_id] = texture;
    sprite_3d = model;
    unit_model = unit;
    outfit_texture = texture;
    city->pedestrianModelUsers[slot]++;
    city->pedestrianOutfitUsers[outfit_id]++;
    leg_dirty = true;
    sprite_3d_type = SPRITE_3D_CUSTOM;
    aabb_dirty = true;
}

PicoGTAPedestrian::~PicoGTAPedestrian()
{
    if (!sprite_3d)
        return;
    sprite_3d = nullptr;
    sprite_3d_type = SPRITE_3D_NONE;
    if (--city->pedestrianOutfitUsers[outfit_id] == 0)
    {
        ENGINE_MEM_DELETE city->pedestrianOutfitTextures[outfit_id];
        city->pedestrianOutfitTextures[outfit_id] = nullptr;
    }
    const int slot = is_woman ? 0 : 1;
    if (--city->pedestrianModelUsers[slot] == 0)
    {
        ENGINE_MEM_DELETE city->pedestrianSharedModels[slot];
        ENGINE_MEM_DELETE city->pedestrianUnitModels[slot];
        city->pedestrianSharedModels[slot] = nullptr;
        city->pedestrianUnitModels[slot] = nullptr;
        city->pedestrianPoseOwners[slot] = nullptr;
    }
}

void PicoGTAPedestrian::render(Draw *draw, Game *game)
{
    if (city)
        city->drawSupportingHill(*this, draw, game);
    Entity::render(draw, game);
}

void PicoGTAPedestrian::update(Game *game)
{
    (void)game;
    if (collisionCooldown > 0)
        --collisionCooldown;
    if (city)
        city->updatePerson(this);

    if (!sprite_3d || !is_visible)
        return;

    const bool moving = hasChangedPosition();
    bool walking = moving;
    float walk_weight = 1.0f;
    if (moving)
    {
        const float dx = position.x - old_position.x;
        const float dy = position.y - old_position.y;
        const float dist = sqrtf(dx * dx + dy * dy);
        walk_phase_step = dist * 0.5f;
        walk_phase += walk_phase_step;
        walk_stop_frames = PICO_GTA_WALK_FRAMES;
        leg_dirty = true;
    }
    else if (walk_stop_frames > 0)
    {
        const int frames_left = walk_stop_frames;
        walk_phase += walk_phase_step;
        walk_stop_frames--;
        walk_weight = static_cast<float>(frames_left - 1) / (PICO_GTA_WALK_FRAMES - 1);
        walking = true;
        leg_dirty = true;
    }
    else if (leg_dirty)
    {
        walking = false;
        walk_weight = 0.0f;
    }

    if (!leg_dirty)
        return;

    pose_walking = walking;
    pose_weight = walk_weight;
    pose_stale = true;
    leg_dirty = moving || walk_stop_frames > 0;
    aabb_dirty = true;
}

// Bind shared model, pose it
void PicoGTAPedestrian::update3DSpritePosition()
{
    if (!sprite_3d)
        return;
    sprite_3d->setPosition(position);
    sprite_3d->setRotation(sprite_rotation);
    sprite_3d->shareTexture(outfit_texture);
    const int slot = is_woman ? 0 : 1;
    if (!pose_stale && city->pedestrianPoseOwners[slot] == this)
        return;
    city->pedestrianPoseOwners[slot] = this;
    pose_stale = false;
    const Sprite3D *unit = unit_model;
    const bool walking = pose_walking;
    const float walk_weight = pose_weight;
    const float swing = walking ? sinf(walk_phase) * 0.6f * walk_weight : 0.0f;
    const float c = cosf(swing);
    const float s = sinf(swing);
    for (int block = 0; block < leg_count; block++)
    {
        const float ss = (block & 1) ? -s : s;
        float knee_angle = 0.0f;
        const bool bends_knee = walking &&
                                (is_woman ? (block >= 2 && block <= 5) : (block >= 2));
        if (bends_knee)
        {
            const float knee_cycle = (block & 1) ? -sinf(walk_phase) : sinf(walk_phase);
            if (knee_cycle > 0.0f)
                knee_angle = knee_cycle * 0.65f * walk_weight;
        }
        const float knee_c = cosf(knee_angle);
        const float knee_s = sinf(knee_angle);
        const float knee_y = leg_pivot_y + (knee_pivot_y - leg_pivot_y) * c;
        const float knee_z = (knee_pivot_y - leg_pivot_y) * ss;
        const int src = is_woman
                            ? (block < 6 ? 132 + block * 12 : 354 + (block - 6) * 12)
                            : (block < 2 ? 174 + block * 12 : 198 + (block - 2) * 12);
        for (int k = 0; k < 12; k++)
        {
            Triangle3D b;
            if (!unit->getTriangle(src + k, b))
                continue;
            const float oy1 = b.y1 - leg_pivot_y;
            const float oy2 = b.y2 - leg_pivot_y;
            const float oy3 = b.y3 - leg_pivot_y;
            float n1y = leg_pivot_y + oy1 * c - b.z1 * ss;
            float n1z = b.z1 * c + oy1 * ss;
            float n2y = leg_pivot_y + oy2 * c - b.z2 * ss;
            float n2z = b.z2 * c + oy2 * ss;
            float n3y = leg_pivot_y + oy3 * c - b.z3 * ss;
            float n3z = b.z3 * c + oy3 * ss;
            if (bends_knee)
            {
                const float dy1 = n1y - knee_y;
                const float dz1 = n1z - knee_z;
                const float dy2 = n2y - knee_y;
                const float dz2 = n2z - knee_z;
                const float dy3 = n3y - knee_y;
                const float dz3 = n3z - knee_z;
                n1y = knee_y + dy1 * knee_c - dz1 * knee_s;
                n1z = knee_z + dz1 * knee_c + dy1 * knee_s;
                n2y = knee_y + dy2 * knee_c - dz2 * knee_s;
                n2z = knee_z + dz2 * knee_c + dy2 * knee_s;
                n3y = knee_y + dy3 * knee_c - dz3 * knee_s;
                n3z = knee_z + dz3 * knee_c + dy3 * knee_s;
            }
            sprite_3d->updateTriangle(src + k, b.x1, n1y, n1z, b.x2, n2y, n2z,
                                      b.x3, n3y, n3z, b.color, b.wireframe);
        }
    }

    const float arm_angle = walking ? sinf(walk_phase) * 0.45f * walk_weight : 0.0f;
    const float arm_c = cosf(arm_angle);
    const float arm_s = sinf(arm_angle);
    for (int block = 0; block < arm_count; block++)
    {
        const bool right_side = is_woman ? (block == 1 || block >= 4) : (block & 1);
        const float arm_ss = right_side ? arm_s : -arm_s;
        const int src = is_woman ? 60 + block * 12 : 114 + block * 12;
        for (int k = 0; k < 12; k++)
        {
            Triangle3D b;
            if (!unit->getTriangle(src + k, b))
                continue;
            const float oy1 = b.y1 - arm_pivot_y;
            const float oy2 = b.y2 - arm_pivot_y;
            const float oy3 = b.y3 - arm_pivot_y;
            const float n1y = arm_pivot_y + oy1 * arm_c - b.z1 * arm_ss;
            const float n1z = b.z1 * arm_c + oy1 * arm_ss;
            const float n2y = arm_pivot_y + oy2 * arm_c - b.z2 * arm_ss;
            const float n2z = b.z2 * arm_c + oy2 * arm_ss;
            const float n3y = arm_pivot_y + oy3 * arm_c - b.z3 * arm_ss;
            const float n3z = b.z3 * arm_c + oy3 * arm_ss;
            sprite_3d->updateTriangle(src + k, b.x1, n1y, n1z, b.x2, n2y, n2z,
                                      b.x3, n3y, n3z, b.color, b.wireframe);
        }
    }
}

void PicoGTAPedestrian::keepOnSidewalk()
{
    cancelSidestep();
    // Cooldown stops ping-pong.
    if (collisionCooldown > 0)
        return;
    collisionCooldown = 30;
    direction.x = -direction.x;
    direction.z = -direction.z;
    set3DSpriteRotation(sprite_rotation + 3.14159265358979323846f);

    float sidewalkX = position.x;
    float sidewalkZ = position.y;

    if (fabsf(direction.z) >= fabsf(direction.x))
    {
        float nearestLane = sidewalkX;
        float nearestDistance = 999.0f;
        const int centerLine = static_cast<int>(floorf(sidewalkX / PicoGTALandscape::ROAD_SPACING + 0.5f));
        for (int line = centerLine - 1; line <= centerLine + 1; ++line)
        {
            const float laneWest = line * PicoGTALandscape::ROAD_SPACING - PicoGTALandscape::SIDEWALK_OFFSET;
            const float laneEast = line * PicoGTALandscape::ROAD_SPACING + PicoGTALandscape::SIDEWALK_OFFSET;
            if (fabsf(sidewalkX - laneWest) < nearestDistance)
            {
                nearestDistance = fabsf(sidewalkX - laneWest);
                nearestLane = laneWest;
            }
            if (fabsf(sidewalkX - laneEast) < nearestDistance)
            {
                nearestDistance = fabsf(sidewalkX - laneEast);
                nearestLane = laneEast;
            }
        }
        sidewalkX = nearestLane;
    }
    else
    {
        float nearestLane = sidewalkZ;
        float nearestDistance = 999.0f;
        const int centerLine = static_cast<int>(floorf(sidewalkZ / PicoGTALandscape::ROAD_SPACING + 0.5f));
        for (int line = centerLine - 1; line <= centerLine + 1; ++line)
        {
            const float laneNorth = line * PicoGTALandscape::ROAD_SPACING - PicoGTALandscape::SIDEWALK_OFFSET;
            const float laneSouth = line * PicoGTALandscape::ROAD_SPACING + PicoGTALandscape::SIDEWALK_OFFSET;
            if (fabsf(sidewalkZ - laneNorth) < nearestDistance)
            {
                nearestDistance = fabsf(sidewalkZ - laneNorth);
                nearestLane = laneNorth;
            }
            if (fabsf(sidewalkZ - laneSouth) < nearestDistance)
            {
                nearestDistance = fabsf(sidewalkZ - laneSouth);
                nearestLane = laneSouth;
            }
        }
        sidewalkZ = nearestLane;
    }

    position_set(sidewalkX, sidewalkZ, position.z);

    float targetX = end_position.x;
    float targetZ = end_position.y;
    if (fabsf(direction.z) >= fabsf(direction.x))
    {
        targetZ = sidewalkZ + direction.z * PicoGTALandscape::ROAD_SPACING;
        if (targetZ > PicoGTALandscape::WORLD_HALF - 4.0f)
            targetZ = PicoGTALandscape::WORLD_HALF - 4.0f;
        if (targetZ < -PicoGTALandscape::WORLD_HALF + 4.0f)
            targetZ = -PicoGTALandscape::WORLD_HALF + 4.0f;
        targetX = sidewalkX;
    }
    else
    {
        targetX = sidewalkX + direction.x * PicoGTALandscape::ROAD_SPACING;
        if (targetX > PicoGTALandscape::WORLD_HALF - 4.0f)
            targetX = PicoGTALandscape::WORLD_HALF - 4.0f;
        if (targetX < -PicoGTALandscape::WORLD_HALF + 4.0f)
            targetX = -PicoGTALandscape::WORLD_HALF + 4.0f;
        targetZ = sidewalkZ;
    }

    setTarget(targetX, targetZ);
    setLeg(0);
    leg_dirty = true;
    aabb_dirty = true;
}

void PicoGTAPedestrian::collision(Entity *other, Game *game)
{
    (void)game;
    if (!other)
        return;
    if (!other->is_visible)
        return;
    if (other->type == ENTITY_NPC)
    {
        const float sameDirection =
            direction.x * other->direction.x + direction.z * other->direction.z;
        const float ahead =
            (other->position.x - position.x) * direction.x +
            (other->position.y - position.y) * direction.z;
        if (sameDirection <= 0.5f || ahead <= 0.0f)
            startSidestep();
        return;
    }
    keepOnSidewalk();
}

void PicoGTAPedestrian::setDirection(float x, float z)
{
    direction.x = x;
    direction.z = z;
}