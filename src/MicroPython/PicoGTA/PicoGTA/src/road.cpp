#include "road.hpp"
#include "building.hpp"
#include "general.hpp"
#include "landscape.hpp"
#include "pico-game-engine/engine/draw.hpp"
#include "pico-game-engine/engine/game.hpp"
#include "pico-game-engine/engine/level.hpp"
#include "pico-game-engine/engine/sprite3d.hpp"
#include <math.h>

#if defined(PICOCALC) && !defined(PICOCALC_ESP32_P4) && !defined(DESKTOP)
#include "../../../PicoCalc/picoware_lcd/picoware_lcd.h"
#endif

namespace
{
    constexpr uint16_t ROAD_TEXTURE_SIZE = 128;
    constexpr unsigned ROAD_TEXTURE_SUBDIVISION_DEPTH = 1;
    constexpr float ROAD_PI = 3.14159265358979323846f;

    const char *const meshPaths[2] = {
        ASSETS_FOLDER "/road-straight.sprite3d",
        ASSETS_FOLDER "/road-bend.sprite3d"};

    const char *const uvPaths[2] = {
        ASSETS_FOLDER "/road-straight.uv",
        ASSETS_FOLDER "/road-bend.uv"};

    int templateIndex(Map::RoadSegmentType type)
    {
        return type == Map::RoadSegmentType::BEND ? 1 : 0;
    }

    const char *hillMeshPath(int part)
    {
        static const char *const paths[Road::HILL_PARTS] = {
            ASSETS_FOLDER "/road-hill-0.sprite3d",
            ASSETS_FOLDER "/road-hill-1.sprite3d",
            ASSETS_FOLDER "/road-hill-2.sprite3d",
            ASSETS_FOLDER "/road-hill-3.sprite3d"};
        return part >= 0 && part < Road::HILL_PARTS ? paths[part] : nullptr;
    }

    const char *hillUvPath(int part)
    {
        static const char *const paths[Road::HILL_PARTS] = {
            ASSETS_FOLDER "/road-hill-0.uv",
            ASSETS_FOLDER "/road-hill-1.uv",
            ASSETS_FOLDER "/road-hill-2.uv",
            ASSETS_FOLDER "/road-hill-3.uv"};
        return part >= 0 && part < Road::HILL_PARTS ? paths[part] : nullptr;
    }
}

bool Road::load(Level *newLevel)
{
    if (!newLevel)
        return false;
    if (isLoaded())
        return level == newLevel;

    level = newLevel;
    for (int i = 0; i < 2; ++i)
    {
        Sprite3D *sprite = ENGINE_MEM_NEW Sprite3D();
        if (!sprite)
        {
            ENGINE_LOG_INFO("[Road:load] Failed to allocate road template\n");
            release();
            return false;
        }
        templates[i] = sprite;
        sprite->setDepthSortEnabled(i == 1);
        if (!sprite->fromPath(meshPaths[i], false) ||
            !sprite->fromUVPath(uvPaths[i]))
        {
            ENGINE_LOG_INFO("[Road:load] Failed to load road template: %s\n", meshPaths[i]);
            release();
            return false;
        }
        if (i == 0)
        {
            if (!sprite->fromTexturePath(ASSETS_FOLDER "/road.rgb565",
                                         ROAD_TEXTURE_SIZE, ROAD_TEXTURE_SIZE))
            {
                ENGINE_LOG_INFO("[Road:load] Failed to load shared road texture\n");
                release();
                return false;
            }
        }
        else if (!sprite->shareTexture(templates[0]))
        {
            ENGINE_LOG_INFO("[Road:load] Failed to share road texture\n");
            release();
            return false;
        }
    }

    for (int part = 0; part < HILL_PARTS; ++part)
    {
        Sprite3D *sprite = ENGINE_MEM_NEW Sprite3D();
        if (!sprite)
        {
            ENGINE_LOG_INFO("[Road:load] Failed to allocate hill road part\n");
            release();
            return false;
        }
        hillParts[part] = sprite;
        sprite->setDepthSortEnabled(true);
        if (!sprite->fromPath(hillMeshPath(part), false) ||
            !sprite->fromUVPath(hillUvPath(part)) ||
            !sprite->shareTexture(templates[0]))
        {
            ENGINE_LOG_INFO("[Road:load] Failed to load hill road part: %d\n", part);
            release();
            return false;
        }
    }
    return true;
}

void Road::release()
{
    for (int i = HILL_PARTS - 1; i >= 0; --i)
    {
        if (hillParts[i])
        {
            ENGINE_MEM_DELETE hillParts[i];
            hillParts[i] = nullptr;
        }
    }
    for (int i = 1; i >= 0; --i)
    {
        if (templates[i])
        {
            ENGINE_MEM_DELETE templates[i];
            templates[i] = nullptr;
        }
    }
    level = nullptr;
}

bool Road::isLoaded() const
{
    if (!templates[0] || !templates[1])
        return false;
    for (int part = 0; part < HILL_PARTS; ++part)
        if (!hillParts[part])
            return false;
    return true;
}

bool Road::samplePath(const Map &map, int axis, int line, float along,
                      float lateralOffset, RoadLocation &out) const
{
    if (axis != 0 && axis != 1)
        return false;
    if (line < -Map::ROAD_GRID_LIMIT || line > Map::ROAD_GRID_LIMIT ||
        along < -Landscape::WORLD_HALF || along > Landscape::WORLD_HALF)
        return false;

    const float spacing = Landscape::ROAD_SPACING;
    int segment = (int)floorf(along / spacing);
    float progress = along / spacing - segment;
    if (segment >= Map::ROAD_GRID_LIMIT)
    {
        segment = Map::ROAD_GRID_LIMIT - 1;
        progress = 1.0f;
    }
    else if (segment < -Map::ROAD_GRID_LIMIT)
    {
        segment = -Map::ROAD_GRID_LIMIT;
        progress = 0.0f;
    }

    Map::RoadProfile profile;
    if (!map.roadProfile(axis, line, segment, progress, profile))
        return false;

    out = RoadLocation();
    out.type = profile.type;
    out.bendDirection = profile.bendDirection;
    if (axis == 0)
    {
        out.x = line * spacing + profile.lateralOffset + lateralOffset;
        out.z = along;
        out.tangentX = profile.lateralDerivative / spacing;
        out.tangentZ = 1.0f;
        out.gradeZ = profile.elevationDerivative / spacing;
    }
    else
    {
        out.x = along;
        out.z = line * spacing + profile.lateralOffset + lateralOffset;
        out.tangentX = 1.0f;
        out.tangentZ = profile.lateralDerivative / spacing;
        out.gradeX = profile.elevationDerivative / spacing;
    }
    out.height = profile.elevation;
    return true;
}

bool Road::surfaceAt(const Map &map, float x, float z, RoadLocation &out) const
{
    const float spacing = Landscape::ROAD_SPACING;
    const float sidewalkEdge =
        Landscape::SIDEWALK_OFFSET + Landscape::SIDEWALK_WIDTH * 0.5f;
    const float roadEdge = Landscape::ROAD_WIDTH * 0.5f;
    bool found = false;
    float bestDistance = Map::ROAD_HILL_BANK_HALF_WIDTH + 1.0f;

    for (int axis = 0; axis < 2; ++axis)
    {
        const float across = axis == 0 ? x : z;
        const float along = axis == 0 ? z : x;
        if (along < -Landscape::WORLD_HALF || along > Landscape::WORLD_HALF)
            continue;

        const int nearestLine = (int)floorf(across / spacing + 0.5f);
        int segment = (int)floorf(along / spacing);
        float progress = along / spacing - segment;
        if (segment >= Map::ROAD_GRID_LIMIT)
        {
            segment = Map::ROAD_GRID_LIMIT - 1;
            progress = 1.0f;
        }
        else if (segment < -Map::ROAD_GRID_LIMIT)
        {
            segment = -Map::ROAD_GRID_LIMIT;
            progress = 0.0f;
        }

        for (int line = nearestLine - 1; line <= nearestLine + 1; ++line)
        {
            if (line < -Map::ROAD_GRID_LIMIT || line > Map::ROAD_GRID_LIMIT)
                continue;

            Map::RoadProfile profile;
            if (!map.roadProfile(axis, line, segment, progress, profile))
                continue;

            const float lateral = across - (line * spacing + profile.lateralOffset);
            const float distance = fabsf(lateral);
            const float surfaceReach = profile.type == Map::RoadSegmentType::HILL
                                           ? Map::ROAD_HILL_BANK_HALF_WIDTH
                                           : sidewalkEdge;
            if (distance > surfaceReach || distance >= bestDistance)
                continue;

            float height = profile.elevation;
            float lateralGrade = 0.0f;
            float gradeScale = 1.0f;
            if (distance <= roadEdge)
                height += Landscape::ROAD_HEIGHT;
            else if (distance <= sidewalkEdge)
                height += Landscape::SIDEWALK_HEIGHT;
            else
            {
                const float bankWidth = Map::ROAD_HILL_BANK_HALF_WIDTH - sidewalkEdge;
                gradeScale = (Map::ROAD_HILL_BANK_HALF_WIDTH - distance) / bankWidth;
                height *= gradeScale;
                lateralGrade = -profile.elevation / bankWidth *
                               (lateral < 0.0f ? -1.0f : 1.0f);
            }

            out = RoadLocation();
            out.x = x;
            out.z = z;
            out.height = height;
            out.type = profile.type;
            out.bendDirection = profile.bendDirection;
            const float alongGrade =
                profile.elevationDerivative / spacing * gradeScale;
            if (axis == 0)
            {
                out.gradeX = lateralGrade;
                out.gradeZ = alongGrade;
                out.tangentX = profile.lateralDerivative / spacing;
                out.tangentZ = 1.0f;
            }
            else
            {
                out.gradeX = alongGrade;
                out.gradeZ = lateralGrade;
                out.tangentX = 1.0f;
                out.tangentZ = profile.lateralDerivative / spacing;
            }
            bestDistance = distance;
            found = true;
        }
    }

    return found;
}

float Road::gradeAt(const Map &map, float x, float z,
                    float directionX, float directionZ) const
{
    RoadLocation location;
    if (!surfaceAt(map, x, z, location))
        return 0.0f;
    const float length = sqrtf(directionX * directionX + directionZ * directionZ);
    if (length <= 0.0001f)
        return 0.0f;
    return (location.gradeX * directionX + location.gradeZ * directionZ) / length;
}

void Road::render(const Map &map, Draw *draw, Game *game,
                  const Camera &camera, bool drawShadow) const
{
    if (!isLoaded() || !level || !draw || !game)
        return;

    for (int axis = 0; axis < 2; ++axis)
    {
        for (int line = -Map::ROAD_GRID_LIMIT; line <= Map::ROAD_GRID_LIMIT; ++line)
        {
            for (int segment = -Map::ROAD_GRID_LIMIT;
                 segment < Map::ROAD_GRID_LIMIT; ++segment)
                renderSegment(map, axis, line, segment, draw, game, camera,
                              drawShadow);
        }
    }
}

void Road::renderSegment(const Map &map, int axis, int line, int segment,
                         Draw *draw, Game *game, const Camera &camera,
                         bool drawShadow) const
{
    Map::RoadProfile profile;
    if (!map.roadProfile(axis, line, segment, 0.5f, profile))
        return;

    const int partCount =
        profile.type == Map::RoadSegmentType::HILL ? HILL_PARTS : 1;
    for (int part = 0; part < partCount; ++part)
        renderSegmentPart(map, axis, line, segment, part, draw, game,
                          camera, drawShadow);
}

void Road::renderSegmentPart(const Map &map, int axis, int line, int segment,
                             int part, Draw *draw, Game *game,
                             const Camera &camera, bool drawShadow) const
{
    if (!isLoaded() || !level || !draw || !game)
        return;

    Map::RoadProfile profile;
    if (!map.roadProfile(axis, line, segment, 0.5f, profile))
        return;

    Sprite3D *sprite = nullptr;
    if (profile.type == Map::RoadSegmentType::HILL)
    {
        if (part < 0 || part >= HILL_PARTS)
            return;
        sprite = hillParts[part];
    }
    else
    {
        if (part != 0)
            return;
        sprite = templates[templateIndex(profile.type)];
    }

    const Vector screen = draw->getDisplaySize();
    const Vector light = level->getLightDirection();
    const float spacing = Landscape::ROAD_SPACING;
    const float sidewalkEdge =
        Landscape::SIDEWALK_OFFSET + Landscape::SIDEWALK_WIDTH * 0.5f;
    const float middle = (segment + 0.5f) * spacing;
    const float centerLine = line * spacing;
    const float lateralExtent =
        profile.type == Map::RoadSegmentType::HILL
            ? Map::ROAD_HILL_BANK_HALF_WIDTH
            : sidewalkEdge +
                  (profile.type == Map::RoadSegmentType::BEND
                       ? Map::ROAD_BEND_AMPLITUDE
                       : 0.0f);
    const float segmentStart = segment * spacing;
    const float segmentEnd = segmentStart + spacing;
    const int worldPart = worldPartForAxis(axis, part);
    const float partStart =
        profile.type == Map::RoadSegmentType::HILL
            ? segmentStart + spacing * worldPart / HILL_PARTS
            : segmentStart;
    const float partEnd =
        profile.type == Map::RoadSegmentType::HILL
            ? segmentStart + spacing * (worldPart + 1) / HILL_PARTS
            : segmentEnd;
    Vector minimum;
    Vector maximum;
    if (axis == 0)
    {
        minimum = Vector(centerLine - lateralExtent, 0.0f,
                         partStart);
        maximum = Vector(centerLine + lateralExtent,
                         Map::ROAD_HILL_HEIGHT + Landscape::ROAD_HEIGHT,
                         partEnd);
        sprite->positionSet(centerLine, middle, 0.0f);
        sprite->setRotation(
            profile.type == Map::RoadSegmentType::BEND &&
                    profile.bendDirection < 0
                ? ROAD_PI
                : 0.0f);
    }
    else
    {
        minimum = Vector(partStart, 0.0f,
                         centerLine - lateralExtent);
        maximum = Vector(partEnd,
                         Map::ROAD_HILL_HEIGHT + Landscape::ROAD_HEIGHT,
                         centerLine + lateralExtent);
        sprite->positionSet(middle, centerLine, 0.0f);
        const float rotation = ROAD_PI * 0.5f;
        sprite->setRotation(
            profile.type == Map::RoadSegmentType::BEND &&
                    profile.bendDirection < 0
                ? rotation + ROAD_PI
                : rotation);
    }

    if (!BuildingModels::boundsMayBeVisible(
            minimum, maximum, camera.position, camera.direction,
            camera.height, screen, drawShadow, light))
        return;
#if defined(PICOCALC) && !defined(PICOCALC_ESP32_P4) && !defined(DESKTOP)
    const bool previous = lcd_set_texture_pixel_pairs(true);
#endif
    level->render3DSprite(sprite, draw, camera.position, camera.direction,
                          camera.height, false, drawShadow,
                          ROAD_TEXTURE_SUBDIVISION_DEPTH);
#if defined(PICOCALC) && !defined(PICOCALC_ESP32_P4) && !defined(DESKTOP)
    lcd_set_texture_pixel_pairs(previous);
#endif
}
