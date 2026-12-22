#include "landscape.hpp"
#include "config.hpp"
#include "road.hpp"
#include "pico-game-engine/engine/game.hpp"
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace
{
    struct RoadSceneryBounds
    {
        float minX;
        float maxX;
        float minZ;
        float maxZ;
    };

    RoadSceneryBounds getRoadSceneryBounds(int axis, int line, int segment,
                                           const PicoGTAMap::RoadProfile &profile,
                                           int part)
    {
        const float sidewalkEdge =
            PicoGTALandscape::SIDEWALK_OFFSET + PicoGTALandscape::SIDEWALK_WIDTH * 0.5f;
        float lateralExtent = sidewalkEdge;
        if (profile.type == PicoGTAMap::RoadSegmentType::BEND)
            lateralExtent += PicoGTAMap::ROAD_BEND_AMPLITUDE;
        else if (profile.type == PicoGTAMap::RoadSegmentType::HILL)
            lateralExtent = PicoGTAMap::ROAD_HILL_BANK_HALF_WIDTH;

        const float lineCenter = line * PicoGTALandscape::ROAD_SPACING;
        const float segmentStart = segment * PicoGTALandscape::ROAD_SPACING;
        const float segmentEnd = segmentStart + PicoGTALandscape::ROAD_SPACING;
        const int worldPart = PicoGTARoad::worldPartForAxis(axis, part);
        const float partStart =
            profile.type == PicoGTAMap::RoadSegmentType::HILL
                ? segmentStart +
                      PicoGTALandscape::ROAD_SPACING * worldPart / PicoGTARoad::HILL_PARTS
                : segmentStart;
        const float partEnd =
            profile.type == PicoGTAMap::RoadSegmentType::HILL
                ? segmentStart +
                      PicoGTALandscape::ROAD_SPACING * (worldPart + 1) /
                          PicoGTARoad::HILL_PARTS
                : segmentEnd;
        return {
            axis == 0 ? lineCenter - lateralExtent : partStart,
            axis == 0 ? lineCenter + lateralExtent : partEnd,
            axis == 0 ? partStart : lineCenter - lateralExtent,
            axis == 0 ? partEnd : lineCenter + lateralExtent};
    }

    bool buildingIntersectsHill(const PicoGTAMap &map, float x, float z,
                                float width, float depth)
    {
        const float minX = x - width * 0.5f;
        const float maxX = x + width * 0.5f;
        const float minZ = z - depth * 0.5f;
        const float maxZ = z + depth * 0.5f;
        const float bankHalfWidth = PicoGTAMap::ROAD_HILL_BANK_HALF_WIDTH;
        const float spacing = PicoGTALandscape::ROAD_SPACING;

        for (int axis = 0; axis < 2; ++axis)
        {
            const float acrossMin = axis == 0 ? minX : minZ;
            const float acrossMax = axis == 0 ? maxX : maxZ;
            const float alongMin = axis == 0 ? minZ : minX;
            const float alongMax = axis == 0 ? maxZ : maxX;
            int firstLine =
                (int)floorf((acrossMin - bankHalfWidth) / spacing);
            int lastLine =
                (int)floorf((acrossMax + bankHalfWidth) / spacing);
            int firstSegment = (int)floorf(alongMin / spacing);
            int lastSegment = (int)floorf(alongMax / spacing);

            if (firstLine < -PicoGTAMap::ROAD_GRID_LIMIT)
                firstLine = -PicoGTAMap::ROAD_GRID_LIMIT;
            if (lastLine > PicoGTAMap::ROAD_GRID_LIMIT)
                lastLine = PicoGTAMap::ROAD_GRID_LIMIT;
            if (firstSegment < -PicoGTAMap::ROAD_GRID_LIMIT)
                firstSegment = -PicoGTAMap::ROAD_GRID_LIMIT;
            if (lastSegment >= PicoGTAMap::ROAD_GRID_LIMIT)
                lastSegment = PicoGTAMap::ROAD_GRID_LIMIT - 1;

            for (int line = firstLine; line <= lastLine; ++line)
            {
                const float lineCenter = line * spacing;
                if (acrossMin > lineCenter + bankHalfWidth ||
                    acrossMax < lineCenter - bankHalfWidth)
                    continue;

                for (int segment = firstSegment;
                     segment <= lastSegment; ++segment)
                {
                    const float segmentStart = segment * spacing;
                    const float segmentEnd = segmentStart + spacing;
                    if (alongMin > segmentEnd || alongMax < segmentStart)
                        continue;

                    PicoGTAMap::RoadProfile profile;
                    if (map.roadProfile(axis, line, segment, 0.5f, profile) &&
                        profile.type == PicoGTAMap::RoadSegmentType::HILL)
                        return true;
                }
            }
        }

        return false;
    }
}

PicoGTALandscape::PicoGTALandscape()
    : anchorX(0.0f),
      anchorZ(0.0f),
      boxEast(0.0f),
      boxNorth(0.0f),
      boxSouth(0.0f),
      boxWest(0.0f),
      buildingCount(0),
      buildingSpecCount(0),
      geometryError(false),
      level(nullptr)
{
}

int PicoGTALandscape::maximumBuildingSlotsInView(float halfExtent) const
{
    int maxPositions[2] = {0, 0};
    for (int axis = 0; axis < 2; ++axis)
    {
        float offsets[20];
        int offsetCount = 0;
        for (int slot = 0; slot < 20; ++slot)
        {
            const float offset = BLOCK_CENTER + blockSlots[slot][axis];
            bool alreadyPresent = false;
            for (int i = 0; i < offsetCount; ++i)
            {
                if (offsets[i] == offset)
                {
                    alreadyPresent = true;
                    break;
                }
            }
            if (!alreadyPresent)
                offsets[offsetCount++] = offset;
        }

        for (int block = -PicoGTAMap::ROAD_GRID_LIMIT;
             block < PicoGTAMap::ROAD_GRID_LIMIT; ++block)
        {
            for (int i = 0; i < offsetCount; ++i)
            {
                const float point = block * ROAD_SPACING + offsets[i];
                // The maximum count occurs when a window edge meets a slot.
                for (int side = -1; side <= 1; side += 2)
                {
                    const float center = point + side * halfExtent;
                    const float windowMin = center - halfExtent;
                    const float windowMax = center + halfExtent;
                    int count = 0;
                    for (int candidateBlock = -PicoGTAMap::ROAD_GRID_LIMIT;
                         candidateBlock < PicoGTAMap::ROAD_GRID_LIMIT;
                         ++candidateBlock)
                    {
                        for (int candidateOffset = 0;
                             candidateOffset < offsetCount;
                             ++candidateOffset)
                        {
                            const float candidate =
                                candidateBlock * ROAD_SPACING +
                                offsets[candidateOffset];
                            if (candidate >= windowMin &&
                                candidate <= windowMax)
                                ++count;
                        }
                    }
                    if (count > maxPositions[axis])
                        maxPositions[axis] = count;
                }
            }
        }
    }

    return maxPositions[0] * maxPositions[1];
}

bool PicoGTALandscape::create(Level *level)
{
    if (!level)
        return false;
    if (this->level != nullptr)
        return this->level == level;

    this->level = level;
    const float buildingViewHalf =
        CITY_FIELD_OF_VIEW + CHUNK_LAG + BUILDING_REACH;
    buildingCapacity = maximumBuildingSlotsInView(buildingViewHalf);
    if (buildingCapacity <= 0)
    {
        ENGINE_LOG_INFO("[PicoGTALandscape:create] Invalid building capacity\n");
        release();
        return false;
    }
#ifdef PICO_GTA_HAS_PSRAM
    const uint32_t specBase =
        PicoGTABuildingSpecPSRAM::reserve((uint32_t)buildingCapacity);
    if (specBase == PicoGTABuildingSpecPSRAM::INVALID)
    {
        ENGINE_LOG_INFO("[PicoGTALandscape:create] Failed to reserve building specs\n");
        release();
        return false;
    }
    PicoGTABuildingSpecPSRAM::retain();
    psramBuildingSpecs = PicoGTABuildingSpecPSRAM(specBase);
#else
    buildingSpecs = ENGINE_MEM_NEW PicoGTABuildingSpecRAM[buildingCapacity];
    if (!buildingSpecs)
    {
        ENGINE_LOG_INFO("[PicoGTALandscape:create] Failed to allocate building specs\n");
        release();
        return false;
    }
#endif
    if (!road.load(level))
    {
        ENGINE_LOG_INFO("[PicoGTALandscape:create] Failed to load reusable road templates\n");
        release();
        return false;
    }

    if (!buildingModels.load(level))
    {
        ENGINE_LOG_INFO("[PicoGTALandscape:create] Failed to load shared building models\n");
        release();
        return false;
    }

    const float roadViewHalf =
        CITY_FIELD_OF_VIEW + CHUNK_LAG + ROAD_SPACING;
    float maxRoadLateralExtent =
        SIDEWALK_OFFSET + SIDEWALK_WIDTH * 0.5f;
    const float bendLateralExtent =
        maxRoadLateralExtent + PicoGTAMap::ROAD_BEND_AMPLITUDE;
    if (bendLateralExtent > maxRoadLateralExtent)
        maxRoadLateralExtent = bendLateralExtent;
    if (PicoGTAMap::ROAD_HILL_BANK_HALF_WIDTH > maxRoadLateralExtent)
        maxRoadLateralExtent = PicoGTAMap::ROAD_HILL_BANK_HALF_WIDTH;

    const int maxRoadLines = 2 * PicoGTAMap::ROAD_GRID_LIMIT + 1;
    const int maxRoadParts =
        2 * PicoGTAMap::ROAD_GRID_LIMIT * PicoGTARoad::HILL_PARTS;
    int roadLinesInView =
        (int)floorf((2.0f * (roadViewHalf + maxRoadLateralExtent)) /
                    ROAD_SPACING) +
        1;
    int roadPartsInView =
        (int)floorf((2.0f * roadViewHalf) /
                    (ROAD_SPACING / PicoGTARoad::HILL_PARTS)) +
        2;
    if (roadLinesInView > maxRoadLines)
        roadLinesInView = maxRoadLines;
    if (roadPartsInView > maxRoadParts)
        roadPartsInView = maxRoadParts;
    roadSceneryCapacity =
        2 * roadLinesInView * roadPartsInView * ROAD_SCENERY_KEYS;

    for (int axis = 0; axis < 2; ++axis)
    {
        for (int line = -PicoGTAMap::ROAD_GRID_LIMIT;
             line <= PicoGTAMap::ROAD_GRID_LIMIT; ++line)
        {
            for (int segment = -PicoGTAMap::ROAD_GRID_LIMIT;
                 segment < PicoGTAMap::ROAD_GRID_LIMIT; ++segment)
            {
                PicoGTAMap::RoadProfile profile;
                if (!map.roadProfile(axis, line, segment, 0.5f, profile))
                {
                    ENGINE_LOG_INFO("[PicoGTALandscape:create] Failed to profile road scenery\n");
                    release();
                    return false;
                }
            }
        }
    }

    roadSceneryRefs = ENGINE_MEM_NEW uint16_t[roadSceneryCapacity];
    if (!roadSceneryRefs)
    {
        ENGINE_LOG_INFO("[PicoGTALandscape:create] Failed to allocate road scenery map\n");
        release();
        return false;
    }

    buildings = ENGINE_MEM_NEW PicoGTABuilding[buildingCapacity];
    if (!buildings)
    {
        ENGINE_LOG_INFO("[PicoGTALandscape:create] Failed to allocate building list\n");
        release();
        return false;
    }

    if (!level->scenery.reserve(buildingCapacity + roadSceneryCapacity))
    {
        ENGINE_LOG_INFO("[PicoGTALandscape:create] Failed to reserve scenery\n");
        release();
        return false;
    }
    CallbackSceneryDraw sceneryDraw;
    sceneryDraw.fn = &PicoGTALandscape::sceneryCallback;
    sceneryDraw.ctx = this;
    level->scenery.setDraw(sceneryDraw);

    return true;
}

void PicoGTALandscape::sceneryCallback(int index, Draw *draw, Game *game,
                                const Camera &camera, void *context)
{
    PicoGTALandscape *landscape = static_cast<PicoGTALandscape *>(context);
    if (!landscape || index < 0)
        return;

    if (index < landscape->buildingCount)
    {
        const PicoGTABuilding &building = landscape->buildings[index];
        landscape->buildingModels.draw(
            building, camera, draw, game,
            landscape->groundHeightAt(building.x, building.z));
        return;
    }

    const int roadIndex = index - landscape->buildingCount;
    if (!draw || !game || !landscape->level ||
        !landscape->roadSceneryRefs ||
        roadIndex >= landscape->roadSceneryCount)
        return;

    const uint16_t roadReference = landscape->roadSceneryRefs[roadIndex];
    const int keyIndex = roadReference % ROAD_SCENERY_KEYS;
    const int part =
        (roadReference / ROAD_SCENERY_KEYS) % PicoGTARoad::HILL_PARTS;
    const int roadIndexWithinGrid =
        roadReference / (ROAD_SCENERY_KEYS * PicoGTARoad::HILL_PARTS);
    const int segmentsPerLine = 2 * PicoGTAMap::ROAD_GRID_LIMIT;
    const int linesPerAxis = segmentsPerLine + 1;
    const int segmentsPerAxis = linesPerAxis * segmentsPerLine;
    const int axis = roadIndexWithinGrid / segmentsPerAxis;
    const int withinAxis = roadIndexWithinGrid % segmentsPerAxis;
    const int line = withinAxis / segmentsPerLine - PicoGTAMap::ROAD_GRID_LIMIT;
    const int segment = withinAxis % segmentsPerLine - PicoGTAMap::ROAD_GRID_LIMIT;

    PicoGTAMap::RoadProfile profile;
    if (!landscape->map.roadProfile(axis, line, segment, 0.5f, profile))
        return;
    if (profile.type != PicoGTAMap::RoadSegmentType::HILL && part != 0)
        return;

    if (profile.type != PicoGTAMap::RoadSegmentType::HILL)
    {
        if (landscape->flatRoadsDrawn)
            return;
        const RoadSceneryBounds bounds =
            getRoadSceneryBounds(axis, line, segment, profile, part);
        const float keyX[] = {bounds.minX, bounds.minX,
                              bounds.maxX, bounds.maxX};
        const float keyZ[] = {bounds.minZ, bounds.maxZ,
                              bounds.minZ, bounds.maxZ};
        int farthestKey = 0;
        float farthestDistance = -1.0f;
        for (int i = 0; i < ROAD_SCENERY_KEYS; ++i)
        {
            const float dx = keyX[i] - camera.position.x;
            const float dz = keyZ[i] - camera.position.y;
            const float distance = dx * dx + dz * dz;
            if (distance > farthestDistance)
            {
                farthestDistance = distance;
                farthestKey = i;
            }
        }

        if (keyIndex != farthestKey)
            return;
    }
    else
    {
        const int id = roadReference / ROAD_SCENERY_KEYS;
        const uint8_t bit = 1u << (id % 8);
        if (!(landscape->pendingHillParts[id / 8] & bit))
            return;
        landscape->pendingHillParts[id / 8] &= ~bit;
    }

    landscape->drawRoadPart(axis, line, segment, part, draw, game, camera);
}

void PicoGTALandscape::drawRoadPart(int axis, int line, int segment, int part,
                             Draw *draw, Game *game, const Camera &camera)
{
    const bool shadow = level->getShadowColor() != 0 &&
                        level->getLightDirection().y > 0.01f;
    road.renderSegmentPart(map, axis, line, segment, part, draw, game, camera, shadow);
}

void PicoGTALandscape::drawFlatRoads(Draw *draw, Game *game, const Camera &camera,
                              PicoGTARoad::HillShadowCallback hillShadows, void *context)
{
    // Flat road and sidewalk meshes receive shadows. Hills retain their normal
    // depth order so a raised road can still occlude actors and their shadows.
    const int segments = PicoGTAMap::ROAD_GRID_LIMIT * 2;
    const int perAxis = segments * (segments + 1);
    for (int i = 0; i < roadSceneryCount; ++i)
    {
        const int ref = roadSceneryRefs[i];
        if (ref % ROAD_SCENERY_KEYS != 0)
            continue;
        const int partId = ref / ROAD_SCENERY_KEYS;
        if (activeHillParts[partId / 8] & (1u << (partId % 8)))
            continue;
        const int piece = partId / PicoGTARoad::HILL_PARTS;
        drawRoadPart(piece / perAxis, (piece % perAxis) / segments - PicoGTAMap::ROAD_GRID_LIMIT,
                     piece % segments - PicoGTAMap::ROAD_GRID_LIMIT, 0, draw, game, camera);
    }
    flatRoadsDrawn = true;
    road.hillShadows = hillShadows;
    road.shadowContext = context;
}

void PicoGTALandscape::beginRender()
{
    flatRoadsDrawn = false;
    road.hillShadows = nullptr;
    memcpy(pendingHillParts, activeHillParts, sizeof(pendingHillParts));
}

bool PicoGTALandscape::groundBlocksSightline(const Camera &camera, const Vector &position) const
{
    const float dx = position.x - camera.position.x;
    const float dz = position.y - camera.position.y;
    const float distance = sqrtf(dx * dx + dz * dz);
    // Sample twice per mesh row, allowing for the road surface thickness.
    const float step = ROAD_SPACING / (2 * PicoGTAMap::ROAD_PROFILE_STEPS);
    for (float d = step; d < distance; d += step)
    {
        const float t = d / distance;
        const float height = camera.height + t * (position.z - camera.height);
        if (height <= PicoGTAMap::ROAD_HILL_HEIGHT + ROAD_HEIGHT &&
            groundHeightAt(camera.position.x + t * dx, camera.position.y + t * dz) >
                height + ROAD_HEIGHT)
            return true;
    }
    return false;
}

void PicoGTALandscape::drawSupportingHill(const Entity &actor, Draw *draw, Game *game)
{
    const Camera &camera = *game->getCamera();
    bool sightlineChecked = false;
    const int limit = PicoGTAMap::ROAD_GRID_LIMIT;
    const float partLength = ROAD_SPACING / PicoGTARoad::HILL_PARTS;
    for (int axis = 0; axis < 2; ++axis)
    {
        const float across = axis == 0 ? actor.position.x : actor.position.y;
        const float acrossMin = axis == 0 ? actor.aabb_min.x : actor.aabb_min.z;
        const float acrossMax = axis == 0 ? actor.aabb_max.x : actor.aabb_max.z;
        const float alongMin = axis == 0 ? actor.aabb_min.z : actor.aabb_min.x;
        const float alongMax = axis == 0 ? actor.aabb_max.z : actor.aabb_max.x;
        const int line = (int)floorf(across / ROAD_SPACING + 0.5f);
        if (line < -limit || line > limit ||
            acrossMax < line * ROAD_SPACING - PicoGTAMap::ROAD_HILL_BANK_HALF_WIDTH ||
            acrossMin > line * ROAD_SPACING + PicoGTAMap::ROAD_HILL_BANK_HALF_WIDTH)
            continue;
        // Include both pieces when the actor straddles a mesh seam.
        const int first = (int)floorf(alongMin / partLength);
        const int last = (int)floorf(alongMax / partLength);
        for (int slot = first; slot <= last; ++slot)
        {
            const int index = slot + limit * PicoGTARoad::HILL_PARTS;
            if (index < 0 || index >= 2 * limit * PicoGTARoad::HILL_PARTS)
                continue;
            const int segment = index / PicoGTARoad::HILL_PARTS - limit;
            const int part = PicoGTARoad::worldPartForAxis(axis, index % PicoGTARoad::HILL_PARTS);
            const int roadIndex =
                (axis * (2 * limit + 1) + line + limit) * (2 * limit) + segment + limit;
            const int id = roadIndex * PicoGTARoad::HILL_PARTS + part;
            const uint8_t bit = 1u << (id % 8);
            if (!(pendingHillParts[id / 8] & bit))
                continue;

            // The section midpoint can be nearer than an actor standing on
            // this surface. Draw it immediately before the first such actor
            // whose feet are visible, keeping more distant traffic behind it.
            if (!sightlineChecked && groundBlocksSightline(camera, actor.position))
                return;
            sightlineChecked = true;
            pendingHillParts[id / 8] &= ~bit;
            drawRoadPart(axis, line, segment, part, draw, game, camera);
        }
    }
}

void PicoGTALandscape::release()
{
    if (roadSceneryRefs)
    {
        ENGINE_MEM_DELETE[] roadSceneryRefs;
        roadSceneryRefs = nullptr;
    }
    if (buildings)
    {
        ENGINE_MEM_DELETE[] buildings;
        buildings = nullptr;
    }
#ifndef PICO_GTA_HAS_PSRAM
    if (buildingSpecs)
    {
        ENGINE_MEM_DELETE[] buildingSpecs;
        buildingSpecs = nullptr;
    }
#endif
    buildingModels.release();
    road.release();
    if (level)
        level->scenery.release();
    level = nullptr;
    buildingCount = 0;
    buildingCapacity = 0;
    roadSceneryCount = 0;
    roadSceneryCapacity = 0;
    buildingSpecCount = 0;
#ifdef PICO_GTA_HAS_PSRAM
    if (psramBuildingSpecs.isValid())
    {
        psramBuildingSpecs = PicoGTABuildingSpecPSRAM();
        PicoGTABuildingSpecPSRAM::release();
    }
#endif
    geometryError = false;
}

void PicoGTALandscape::buildAround(float centerX, float centerZ)
{
    anchorX = centerX;
    anchorZ = centerZ;
    fillCity(centerX, centerZ);
}

void PicoGTALandscape::update(const Entity *player)
{
    if (!player || !player->hasChangedPosition())
        return;

    const float offsetX = player->position.x - anchorX;
    const float offsetZ = player->position.y - anchorZ;
    if (offsetX > CHUNK_LAG || offsetX < -CHUNK_LAG ||
        offsetZ > CHUNK_LAG || offsetZ < -CHUNK_LAG)
    {
        anchorX = player->position.x;
        anchorZ = player->position.y;
        fillCity(anchorX, anchorZ);
    }
}

bool PicoGTALandscape::sampleRoad(int axis, int line, float along, float lateralOffset,
                           PicoGTARoadLocation &out) const
{
    return road.samplePath(map, axis, line, along, lateralOffset, out);
}

float PicoGTALandscape::groundHeightAt(float x, float z) const
{
    PicoGTARoadLocation location;
    return road.surfaceAt(map, x, z, location) ? location.height : 0.0f;
}

float PicoGTALandscape::roadGradeAt(float x, float z,
                             float directionX, float directionZ) const
{
    return road.gradeAt(map, x, z, directionX, directionZ);
}

void PicoGTALandscape::applyRoadElevation(Entity *entity) const
{
    if (!entity)
        return;

    const bool horizontalPositionChanged = entity->hasChangedPosition();
    const float height = groundHeightAt(entity->position.x, entity->position.y);
    const bool heightChanged = entity->position.z != height;
    if (heightChanged)
        entity->position.z = height;
    if (heightChanged || horizontalPositionChanged)
    {
        entity->moved = true;
        entity->aabb_dirty = true;
    }
    if (entity->has3DSprite())
        entity->Entity::update3DSpritePosition();
}

bool PicoGTALandscape::blocked(float x, float z, bool isCar,
                        float fromX, float fromZ) const
{
    const float radius = isCar ? CAR_RADIUS : WALKER_RADIUS;
    const float limit = WORLD_HALF - radius;
    if (fabsf(x) > limit || fabsf(z) > limit)
        return true;

    for (int i = 0; i < buildingCount; ++i)
    {
        const PicoGTABuilding &building = buildings[i];
        if (building.isEnterable &&
            (!isCar || building.type == PICO_GTA_BUILDING_TYPE_GARAGE))
        {
            if (building.walkPassable(x, z, fromX, fromZ))
                continue;
            if (building.contains(x, z, radius))
                return true;
            continue;
        }
        if (building.contains(x, z, radius))
            return true;
    }
    return false;
}

bool PicoGTALandscape::insideBuilding(float x, float z) const
{
    for (int i = 0; i < buildingCount; ++i)
    {
        if (buildings[i].isEnterable &&
            buildings[i].contains(x, z))
            return true;
    }
    return false;
}

bool PicoGTALandscape::crossesBuilding(float x0, float z0, float x1, float z1) const
{
    for (int i = 0; i < buildingCount; ++i)
    {
        if (buildings[i].intersectsSegment(x0, z0, x1, z1))
            return true;
    }
    return false;
}

const PicoGTABuilding *PicoGTALandscape::getBuilding(int index) const
{
    if (index < 0 || index >= buildingCount)
        return nullptr;
    return &buildings[index];
}

bool PicoGTALandscape::loadBuildingSpec(uint16_t index, PicoGTABuildingSpecRAM &out) const
{
#ifdef PICO_GTA_HAS_PSRAM
    return psramBuildingSpecs.at(index).read(out);
#else
    out = buildingSpecs[index];
    return true;
#endif
}

bool PicoGTALandscape::storeBuildingSpec(uint16_t index, const PicoGTABuildingSpecRAM &spec)
{
#ifdef PICO_GTA_HAS_PSRAM
    return psramBuildingSpecs.at(index).set(spec);
#else
    buildingSpecs[index] = spec;
    return true;
#endif
}

void PicoGTALandscape::addBuilding(const PicoGTABuildingSpecRAM &spec)
{
    if (buildingCount >= buildingCapacity)
    {
        geometryError = true;
        return;
    }

    const bool isHouse = spec.getType() == 1;
    const bool isTower = spec.getType() == 2;
    PicoGTABuildingType buildingType;
    if (isHouse)
    {
        buildingType = PICO_GTA_BUILDING_TYPE_HOUSE;
    }
    else if (isTower)
    {
        buildingType = PICO_GTA_BUILDING_TYPE_OFFICE;
    }
    else
    {
        const int commercialType =
            (spec.getCol() * 3 + spec.getRow() * 5 + spec.getSlot() * 7) & 3;
        switch (commercialType)
        {
        case 1:
            buildingType = PICO_GTA_BUILDING_TYPE_OFFICE;
            break;
        case 2:
            buildingType = PICO_GTA_BUILDING_TYPE_WAREHOUSE;
            break;
        case 3:
            buildingType = PICO_GTA_BUILDING_TYPE_GARAGE;
            break;
        case 0:
        default:
            buildingType = PICO_GTA_BUILDING_TYPE_SHOP;
            break;
        }
    }
    PicoGTABuilding &building = buildings[buildingCount];
    building = PicoGTABuilding(
        spec.getX(), spec.getZ(), spec.getWidth(), spec.getDepth(),
        spec.getHeight(), buildingType);
    building.variant = spec.getVariant();
    building.facing = spec.getFacing();

    if (!level->scenery.add(building.x, building.z))
    {
        geometryError = true;
        return;
    }
    ++buildingCount;
}

void PicoGTALandscape::fillCity(float centerX, float centerZ)
{
    memset(activeHillParts, 0, sizeof(activeHillParts));
    if (!level)
        return;

    geometryError = false;
    level->scenery.clear();
    buildingCount = 0;
    roadSceneryCount = 0;
    buildingSpecCount = 0;

    const float half = CITY_FIELD_OF_VIEW + CHUNK_LAG;
    boxWest = centerX - half;
    boxEast = centerX + half;
    boxNorth = centerZ - half;
    boxSouth = centerZ + half;

    addBlocks(centerX, centerZ);
    for (int i = 1; i < buildingSpecCount; ++i)
    {
        PicoGTABuildingSpecRAM key;
        loadBuildingSpec(i, key);
        int j = i - 1;
        PicoGTABuildingSpecRAM shifted;
        while (j >= 0 && loadBuildingSpec(j, shifted) &&
               shifted.getDistance() < key.getDistance())
        {
            storeBuildingSpec(j + 1, shifted);
            --j;
        }
        storeBuildingSpec(j + 1, key);
    }

    for (int specIndex = 0; specIndex < buildingSpecCount; ++specIndex)
    {
        PicoGTABuildingSpecRAM spec;
        loadBuildingSpec(specIndex, spec);
        addBuilding(spec);
    }

    // Keep one extra segment beyond the building window for the road horizon.
    const float roadCullPadding = ROAD_SPACING;
    const float roadWest = boxWest - roadCullPadding;
    const float roadEast = boxEast + roadCullPadding;
    const float roadNorth = boxNorth - roadCullPadding;
    const float roadSouth = boxSouth + roadCullPadding;
    int roadPieceIndex = 0;
    for (int axis = 0; axis < 2; ++axis)
    {
        for (int line = -PicoGTAMap::ROAD_GRID_LIMIT;
             line <= PicoGTAMap::ROAD_GRID_LIMIT; ++line)
        {
            for (int segment = -PicoGTAMap::ROAD_GRID_LIMIT;
                 segment < PicoGTAMap::ROAD_GRID_LIMIT; ++segment)
            {
                const int currentRoadPieceIndex = roadPieceIndex++;
                PicoGTAMap::RoadProfile profile;
                if (!map.roadProfile(axis, line, segment, 0.5f, profile))
                {
                    geometryError = true;
                    continue;
                }

                const int partCount =
                    profile.type == PicoGTAMap::RoadSegmentType::HILL
                        ? PicoGTARoad::HILL_PARTS
                        : 1;
                for (int part = 0; part < partCount; ++part)
                {
                    const RoadSceneryBounds bounds =
                        getRoadSceneryBounds(axis, line, segment, profile, part);
                    if (bounds.maxX < roadWest || bounds.minX > roadEast ||
                        bounds.maxZ < roadNorth || bounds.minZ > roadSouth)
                        continue;

                    const bool hill = profile.type == PicoGTAMap::RoadSegmentType::HILL;
                    // Sort each hill section at the road center so its bank
                    // can cover actors beyond the ridge.
                    const float keyX[] = {hill ? (bounds.minX + bounds.maxX) * 0.5f : bounds.minX,
                                          bounds.minX, bounds.maxX, bounds.maxX};
                    const float keyZ[] = {hill ? (bounds.minZ + bounds.maxZ) * 0.5f : bounds.minZ,
                                          bounds.maxZ, bounds.minZ, bounds.maxZ};
                    const int keyCount = hill ? 1 : ROAD_SCENERY_KEYS;
                    for (int i = 0; i < keyCount; ++i)
                    {
                        const int reference =
                            currentRoadPieceIndex * PicoGTARoad::HILL_PARTS *
                                ROAD_SCENERY_KEYS +
                            part * ROAD_SCENERY_KEYS + i;
                        if (roadSceneryCount >= roadSceneryCapacity ||
                            reference >= MAX_ROAD_SCENERY_ITEMS)
                        {
                            geometryError = true;
                            continue;
                        }
                        if (!level->scenery.add(keyX[i], keyZ[i]))
                        {
                            geometryError = true;
                            continue;
                        }

                        if (hill)
                        {
                            const int id = reference / ROAD_SCENERY_KEYS;
                            activeHillParts[id / 8] |= 1u << (id % 8);
                        }
                        roadSceneryRefs[roadSceneryCount++] =
                            (uint16_t)reference;
                    }
                }
            }
        }
    }

    if (geometryError)
        ENGINE_LOG_INFO("[PicoGTALandscape] City geometry data exceeded its fixed capacity\n");
}

void PicoGTALandscape::addBlocks(float centerX, float centerZ)
{
    const int firstCol = (int)floorf((boxWest - BLOCK_REACH) / ROAD_SPACING);
    const int lastCol = (int)floorf((boxEast + BLOCK_REACH) / ROAD_SPACING);
    const int firstRow = (int)floorf((boxNorth - BLOCK_REACH) / ROAD_SPACING);
    const int lastRow = (int)floorf((boxSouth + BLOCK_REACH) / ROAD_SPACING);

    for (int col = firstCol; col <= lastCol; ++col)
    {
        if (col < -PicoGTAMap::ROAD_GRID_LIMIT ||
            col >= PicoGTAMap::ROAD_GRID_LIMIT)
            continue;
        const float blockX = col * ROAD_SPACING + BLOCK_CENTER;
        for (int row = firstRow; row <= lastRow; ++row)
        {
            if (row < -PicoGTAMap::ROAD_GRID_LIMIT ||
                row >= PicoGTAMap::ROAD_GRID_LIMIT)
                continue;
            const float blockZ = row * ROAD_SPACING + BLOCK_CENTER;
            addBlock(col, row, blockX, blockZ, centerX, centerZ);
        }
    }
}

void PicoGTALandscape::addBlock(int col, int row, float blockX, float blockZ,
                         float centerX, float centerZ)
{
    for (int index = 0; index < BLOCK_SLOTS; ++index)
    {
        const float x = blockX + blockSlots[index][0];
        const float z = blockZ + blockSlots[index][1];
        if (x < boxWest - BUILDING_REACH || x > boxEast + BUILDING_REACH ||
            z < boxNorth - BUILDING_REACH || z > boxSouth + BUILDING_REACH)
            continue;

        PicoGTABuildingSpecRAM spec;
        if (!makeBuildingSpec(col, row, index, x, z, spec))
            continue;

        if (buildingSpecCount >= buildingCapacity)
        {
            geometryError = true;
            continue;
        }
        const float dx = x - centerX;
        const float dz = z - centerZ;
        spec.distance = dx * dx + dz * dz;
        if (!storeBuildingSpec(buildingSpecCount, spec))
        {
            geometryError = true;
            continue;
        }
        ++buildingSpecCount;
    }
}

bool PicoGTALandscape::makeBuildingSpec(int col, int row, int index, float x, float z,
                                 PicoGTABuildingSpecRAM &spec) const
{
    constexpr float buildingHeightScale = 1.5f;
    const uint32_t detail = map.cellHash(col, row, index + 2);
    float width = 9.0f + (detail >> 4) % 5;
    float depth = 9.0f + (detail >> 7) % 5;
    float height = 3.2f + ((detail >> 10) % 5) * 0.9f;
    const int type = (detail >> 12) % 3;
    if (type == 1)
    {
        width = 7.0f;
        depth = 7.0f;
        height = 2.5f;
    }
    else if (type == 2)
    {
        height = 10.0f + (detail >> 10) % 6;
    }
    if (buildingIntersectsHill(map, x, z, width, depth))
        return false;
    height *= buildingHeightScale;

    spec.col = col;
    spec.row = row;
    spec.slot = index;
    spec.x = x;
    spec.z = z;
    spec.width = width;
    spec.depth = depth;
    spec.height = height;
    spec.wallColor = buildingColors[detail % 8][0];
    spec.roofColor = buildingColors[detail % 8][1];
    spec.type = type;
    spec.variant = (detail >> 16) % PicoGTABuildingModels::VARIANT_COUNT;

    // Doors face the nearest street; corner lots pick one of their two streets
    const float slotX = blockSlots[index][0];
    const float slotZ = blockSlots[index][1];
    const float edgeX = 28.5f - fabsf(slotX);
    const float edgeZ = 28.5f - fabsf(slotZ);
    const uint8_t faceX = slotX < 0.0f ? 3 : 1;
    const uint8_t faceZ = slotZ < 0.0f ? 2 : 0;
    if (edgeX < 0.1f && edgeZ < 0.1f)
        spec.facing = ((detail >> 20) & 1) ? faceX : faceZ;
    else
        spec.facing = edgeX < edgeZ ? faceX : faceZ;
    return true;
}

bool PicoGTALandscape::mapBuilding(int col, int row, int slot, PicoGTABuildingSpecRAM &spec) const
{
    const float x = col * ROAD_SPACING + BLOCK_CENTER + blockSlots[slot][0];
    const float z = row * ROAD_SPACING + BLOCK_CENTER + blockSlots[slot][1];
    return makeBuildingSpec(col, row, slot, x, z, spec);
}
