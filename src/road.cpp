#include "road.hpp"
#include "building.hpp"
#include "general.hpp"
#include "landscape.hpp"
#include "pico-game-engine/engine/draw.hpp"
#include "pico-game-engine/engine/game.hpp"
#include "pico-game-engine/engine/level.hpp"
#include "pico-game-engine/engine/sprite3d.hpp"
#include <math.h>

namespace
{
    constexpr float ROAD_PI = 3.14159265358979323846f;

    const char *const meshPaths[] = {
        ASSETS_FOLDER "/road-flat-straight.sprite3d",
        ASSETS_FOLDER "/road-flat-bend.sprite3d",
        ASSETS_FOLDER "/road-flat-hill-0.sprite3d",
        ASSETS_FOLDER "/road-flat-hill-1.sprite3d",
        ASSETS_FOLDER "/road-flat-hill-2.sprite3d",
        ASSETS_FOLDER "/road-flat-hill-3.sprite3d"};

    int templateIndex(PicoGTAMap::RoadSegmentType type)
    {
        return type == PicoGTAMap::RoadSegmentType::BEND ? 1 : 0;
    }
}

bool PicoGTARoad::load(Level *newLevel)
{
    if (!newLevel)
        return false;
    if (isLoaded())
        return level == newLevel;

    for (int i = 0; i < 2 + HILL_PARTS; ++i)
    {
        Sprite3D *sprite = ENGINE_MEM_NEW Sprite3D();
        if (i < 2)
            templates[i] = sprite;
        else
            hillParts[i - 2] = sprite;
        if (!sprite || !sprite->fromPath(meshPaths[i], false))
        {
            ENGINE_LOG_INFO("[PicoGTARoad:load] Failed to load road mesh: %s\n", meshPaths[i]);
            release();
            return false;
        }
        sprite->setDepthSortEnabled(i != 0);
    }
    level = newLevel;
    return true;
}

void PicoGTARoad::release()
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

bool PicoGTARoad::isLoaded() const
{
    if (!templates[0] || !templates[1])
        return false;
    for (int part = 0; part < HILL_PARTS; ++part)
        if (!hillParts[part])
            return false;
    return true;
}

bool PicoGTARoad::samplePath(const PicoGTAMap &map, int axis, int line, float along,
                      float lateralOffset, PicoGTARoadLocation &out) const
{
    if (axis != 0 && axis != 1)
        return false;
    if (line < -PicoGTAMap::ROAD_GRID_LIMIT || line > PicoGTAMap::ROAD_GRID_LIMIT ||
        along < -PicoGTALandscape::WORLD_HALF || along > PicoGTALandscape::WORLD_HALF)
        return false;

    const float spacing = PicoGTALandscape::ROAD_SPACING;
    int segment = (int)floorf(along / spacing);
    float progress = along / spacing - segment;
    if (segment >= PicoGTAMap::ROAD_GRID_LIMIT)
    {
        segment = PicoGTAMap::ROAD_GRID_LIMIT - 1;
        progress = 1.0f;
    }
    else if (segment < -PicoGTAMap::ROAD_GRID_LIMIT)
    {
        segment = -PicoGTAMap::ROAD_GRID_LIMIT;
        progress = 0.0f;
    }

    PicoGTAMap::RoadProfile profile;
    if (!map.roadProfile(axis, line, segment, progress, profile))
        return false;

    out = PicoGTARoadLocation();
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

bool PicoGTARoad::surfaceAt(const PicoGTAMap &map, float x, float z, PicoGTARoadLocation &out) const
{
    const float spacing = PicoGTALandscape::ROAD_SPACING;
    const float sidewalkEdge =
        PicoGTALandscape::SIDEWALK_OFFSET + PicoGTALandscape::SIDEWALK_WIDTH * 0.5f;
    const float roadEdge = PicoGTALandscape::ROAD_WIDTH * 0.5f;
    bool found = false;
    float bestDistance = PicoGTAMap::ROAD_HILL_BANK_HALF_WIDTH + 1.0f;

    for (int axis = 0; axis < 2; ++axis)
    {
        const float across = axis == 0 ? x : z;
        const float along = axis == 0 ? z : x;
        if (along < -PicoGTALandscape::WORLD_HALF || along > PicoGTALandscape::WORLD_HALF)
            continue;

        const int nearestLine = (int)floorf(across / spacing + 0.5f);
        int segment = (int)floorf(along / spacing);
        float progress = along / spacing - segment;
        if (segment >= PicoGTAMap::ROAD_GRID_LIMIT)
        {
            segment = PicoGTAMap::ROAD_GRID_LIMIT - 1;
            progress = 1.0f;
        }
        else if (segment < -PicoGTAMap::ROAD_GRID_LIMIT)
        {
            segment = -PicoGTAMap::ROAD_GRID_LIMIT;
            progress = 0.0f;
        }

        for (int line = nearestLine - 1; line <= nearestLine + 1; ++line)
        {
            if (line < -PicoGTAMap::ROAD_GRID_LIMIT || line > PicoGTAMap::ROAD_GRID_LIMIT)
                continue;

            PicoGTAMap::RoadProfile profile;
            if (!map.roadProfile(axis, line, segment, progress, profile))
                continue;

            const float lateral = across - (line * spacing + profile.lateralOffset);
            const float distance = fabsf(lateral);
            const float surfaceReach = profile.type == PicoGTAMap::RoadSegmentType::HILL
                                           ? PicoGTAMap::ROAD_HILL_BANK_HALF_WIDTH
                                           : sidewalkEdge;
            if (distance > surfaceReach || distance >= bestDistance)
                continue;

            float height = profile.elevation;
            float lateralGrade = 0.0f;
            float gradeScale = 1.0f;
            if (distance <= roadEdge)
                height += PicoGTALandscape::ROAD_HEIGHT;
            else if (distance <= sidewalkEdge)
                height += PicoGTALandscape::SIDEWALK_HEIGHT;
            else
            {
                const float bankWidth = PicoGTAMap::ROAD_HILL_BANK_HALF_WIDTH - sidewalkEdge;
                gradeScale = (PicoGTAMap::ROAD_HILL_BANK_HALF_WIDTH - distance) / bankWidth;
                height *= gradeScale;
                lateralGrade = -profile.elevation / bankWidth *
                               (lateral < 0.0f ? -1.0f : 1.0f);
            }

            out = PicoGTARoadLocation();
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

float PicoGTARoad::gradeAt(const PicoGTAMap &map, float x, float z,
                    float directionX, float directionZ) const
{
    PicoGTARoadLocation location;
    if (!surfaceAt(map, x, z, location))
        return 0.0f;
    const float length = sqrtf(directionX * directionX + directionZ * directionZ);
    if (length <= 0.0001f)
        return 0.0f;
    return (location.gradeX * directionX + location.gradeZ * directionZ) / length;
}

void PicoGTARoad::render(const PicoGTAMap &map, Draw *draw, Game *game,
                  const Camera &camera, bool drawShadow) const
{
    if (!isLoaded() || !level || !draw || !game)
        return;

    for (int axis = 0; axis < 2; ++axis)
    {
        for (int line = -PicoGTAMap::ROAD_GRID_LIMIT; line <= PicoGTAMap::ROAD_GRID_LIMIT; ++line)
        {
            for (int segment = -PicoGTAMap::ROAD_GRID_LIMIT;
                 segment < PicoGTAMap::ROAD_GRID_LIMIT; ++segment)
                renderSegment(map, axis, line, segment, draw, game, camera,
                              drawShadow);
        }
    }
}

void PicoGTARoad::renderSegment(const PicoGTAMap &map, int axis, int line, int segment,
                         Draw *draw, Game *game, const Camera &camera,
                         bool drawShadow) const
{
    PicoGTAMap::RoadProfile profile;
    if (!map.roadProfile(axis, line, segment, 0.5f, profile))
        return;

    const int partCount =
        profile.type == PicoGTAMap::RoadSegmentType::HILL ? HILL_PARTS : 1;
    for (int part = 0; part < partCount; ++part)
        renderSegmentPart(map, axis, line, segment, part, draw, game,
                          camera, drawShadow);
}

void PicoGTARoad::renderSegmentPart(const PicoGTAMap &map, int axis, int line, int segment,
                             int part, Draw *draw, Game *game,
                             const Camera &camera, bool drawShadow) const
{
    if (!isLoaded() || !level || !draw || !game)
        return;

    PicoGTAMap::RoadProfile profile;
    if (!map.roadProfile(axis, line, segment, 0.5f, profile))
        return;

    Sprite3D *sprite = nullptr;
    if (profile.type == PicoGTAMap::RoadSegmentType::HILL)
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
    const float spacing = PicoGTALandscape::ROAD_SPACING;
    const float sidewalkEdge =
        PicoGTALandscape::SIDEWALK_OFFSET + PicoGTALandscape::SIDEWALK_WIDTH * 0.5f;
    const float middle = (segment + 0.5f) * spacing;
    const float centerLine = line * spacing;
    const float lateralExtent =
        profile.type == PicoGTAMap::RoadSegmentType::HILL
            ? PicoGTAMap::ROAD_HILL_BANK_HALF_WIDTH
            : sidewalkEdge +
                  (profile.type == PicoGTAMap::RoadSegmentType::BEND
                       ? PicoGTAMap::ROAD_BEND_AMPLITUDE
                       : 0.0f);
    const float segmentStart = segment * spacing;
    const float segmentEnd = segmentStart + spacing;
    const int worldPart = worldPartForAxis(axis, part);
    const float partStart =
        profile.type == PicoGTAMap::RoadSegmentType::HILL
            ? segmentStart + spacing * worldPart / HILL_PARTS
            : segmentStart;
    const float partEnd =
        profile.type == PicoGTAMap::RoadSegmentType::HILL
            ? segmentStart + spacing * (worldPart + 1) / HILL_PARTS
            : segmentEnd;
    Vector minimum;
    Vector maximum;
    if (axis == 0)
    {
        minimum = Vector(centerLine - lateralExtent, 0.0f,
                         partStart);
        maximum = Vector(centerLine + lateralExtent,
                         PicoGTAMap::ROAD_HILL_HEIGHT + PicoGTALandscape::ROAD_HEIGHT,
                         partEnd);
        sprite->positionSet(centerLine, middle, 0.0f);
        sprite->setRotation(
            profile.type == PicoGTAMap::RoadSegmentType::BEND &&
                    profile.bendDirection < 0
                ? ROAD_PI
                : 0.0f);
    }
    else
    {
        minimum = Vector(partStart, 0.0f,
                         centerLine - lateralExtent);
        maximum = Vector(partEnd,
                         PicoGTAMap::ROAD_HILL_HEIGHT + PicoGTALandscape::ROAD_HEIGHT,
                         centerLine + lateralExtent);
        sprite->positionSet(middle, centerLine, 0.0f);
        const float rotation = ROAD_PI * 0.5f;
        sprite->setRotation(
            profile.type == PicoGTAMap::RoadSegmentType::BEND &&
                    profile.bendDirection < 0
                ? rotation + ROAD_PI
                : rotation);
    }

    if (!PicoGTABuildingModels::boundsMayBeVisible(
            minimum, maximum, camera.position, camera.direction,
            camera.height, screen, drawShadow, light))
        return;
    level->render3DSprite(sprite, draw, camera.position, camera.direction,
                          camera.height, false, drawShadow);
    if (hillShadows && profile.type == PicoGTAMap::RoadSegmentType::HILL)
        hillShadows(shadowContext, draw, camera, *sprite, minimum, maximum);
}
