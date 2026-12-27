#pragma once
#include "building.hpp"
#include "building_spec.hpp"
#include "general.hpp"
#include "map.hpp"
#include "pico-game-engine/engine/entity.hpp"
#include "pico-game-engine/engine/level.hpp"
#include "road.hpp"

class PicoGTALandscape
{
public:
    static constexpr float BLOCK_CENTER = 42.0f;
    static constexpr float BLOCK_REACH = 40.0f;
    static constexpr float BUILDING_REACH = 8.0f;
    static constexpr float CAR_RADIUS = 1.10f;
    static constexpr float WALKER_RADIUS = 0.72f;
    static constexpr float CHUNK_LAG = 12.0f;
#ifndef PICO_GTA_CITY_FIELD_OF_VIEW
    static constexpr float CITY_FIELD_OF_VIEW = 480.0f; // current maximum field of view
#else
    static constexpr float CITY_FIELD_OF_VIEW = PICO_GTA_CITY_FIELD_OF_VIEW <= 480.0f ? PICO_GTA_CITY_FIELD_OF_VIEW : 100.0f;
#endif
    static constexpr float ROAD_HEIGHT = 0.06f;
    static constexpr float ROAD_SPACING = 84.0f;
    static constexpr float ROAD_WIDTH = 5.5f;
    static constexpr float SIDEWALK_HEIGHT = ROAD_HEIGHT;
    static constexpr float SIDEWALK_OFFSET = 3.35f;
    static constexpr float SIDEWALK_WIDTH = 1.2f;
    static constexpr float WORLD_HALF = 420.0f;
    static constexpr float WORLD_SIZE = 840.0f;

    enum Color : uint16_t
    {
        COLOR_BLACK = 0x0000,
        COLOR_CEILING = 0x734E,
        COLOR_DOOR = 0x1080,
        COLOR_FLOOR = 0x9C8A,
        COLOR_GLASS = 0x5D9B,
        COLOR_GROUND = 0xBDF7,
        COLOR_HORIZON = 0x8C71,
        COLOR_LEAF = 0x07E0,
        COLOR_LINE = 0xFFE0,
        COLOR_PLAYER = 0x07FF,
        COLOR_ROAD = 0x39C7,
        COLOR_ROOF = 0x632C,
        COLOR_SIDEWALK = 0xD69A,
        COLOR_SKIN = 0xFD20,
        COLOR_SKY = 0x5D9F,
        COLOR_TRUNK = 0x6B4D,
        COLOR_WINDOW = 0x2A8A
    };

    enum
    {
        ROAD_SCENERY_KEYS = 4,
        MAX_ROAD_SCENERY_ITEMS =
                2 *
            (2 * PicoGTAMap::ROAD_GRID_LIMIT + 1) *
            (2 * PicoGTAMap::ROAD_GRID_LIMIT) * PicoGTARoad::HILL_PARTS *
            ROAD_SCENERY_KEYS
    };

    static constexpr int BLOCK_SLOTS = 20;
    PicoGTALandscape();
    bool mapBuilding(int col, int row, int slot, PicoGTABuildingSpecRAM &spec) const;

    void beginRender();
    void drawFlatRoads(Draw *draw, Game *game, const Camera &camera,
                       PicoGTARoad::HillShadowCallback hillShadows, void *context);
    void drawSupportingHill(const Entity &actor, Draw *draw, Game *game);
    void applyRoadElevation(Entity *entity) const;
    bool blocked(float x, float z, bool isCar,
                 float fromX = 0.0f, float fromZ = 0.0f) const;
    void buildAround(float centerX, float centerZ);
    bool create(Level *level);
    bool crossesBuilding(float x0, float z0, float x1, float z1) const;
    const PicoGTABuilding *getBuilding(int index) const;
    int getBuildingCount() const { return buildingCount; }
    float groundHeightAt(float x, float z) const;
    bool hasGeometryError() const { return geometryError; }
    bool insideBuilding(float x, float z) const;
    float roadGradeAt(float x, float z, float directionX, float directionZ) const;
    void release();
    bool sampleRoad(int axis, int line, float along, float lateralOffset,
                    PicoGTARoadLocation &out) const;
    void update(const Entity *player);

private:
    bool makeBuildingSpec(int col, int row, int index, float x, float z, PicoGTABuildingSpecRAM &spec) const;
    void addBlock(int col, int row, float blockX, float blockZ,
                  float centerX, float centerZ);
    void addBlocks(float centerX, float centerZ);
    int maximumBuildingSlotsInView(float halfExtent) const;
    void addBuilding(const PicoGTABuildingSpecRAM &spec);
    static void sceneryCallback(int index, Draw *draw, Game *game,
                                const Camera &camera, void *context);
    bool groundBlocksSightline(const Camera &camera, const Vector &position) const;
    void drawRoadPart(int axis, int line, int segment, int part, Draw *draw,
                      Game *game, const Camera &camera);
    static constexpr int HILL_MASK_BYTES =
        (MAX_ROAD_SCENERY_ITEMS / ROAD_SCENERY_KEYS + 7) / 8;
    uint8_t activeHillParts[HILL_MASK_BYTES] = {};
    uint8_t pendingHillParts[HILL_MASK_BYTES] = {};
    void fillCity(float centerX, float centerZ);
    bool loadBuildingSpec(uint16_t index, PicoGTABuildingSpecRAM &out) const;
    bool storeBuildingSpec(uint16_t index, const PicoGTABuildingSpecRAM &spec);

    bool flatRoadsDrawn = false;
    float anchorX;
    float anchorZ;
    const float blockSlots[BLOCK_SLOTS][2] = {
        {-28.5f, -28.5f},
        {-28.5f, -9.5f},
        {-28.5f, 9.5f},
        {-28.5f, 28.5f},
        {-15.5f, -28.5f},
        {-15.5f, -9.5f},
        {-15.5f, 9.5f},
        {-15.5f, 28.5f},
        {0.0f, -28.5f},
        {0.0f, -9.5f},
        {0.0f, 9.5f},
        {0.0f, 28.5f},
        {15.5f, -28.5f},
        {15.5f, -9.5f},
        {15.5f, 9.5f},
        {15.5f, 28.5f},
        {28.5f, -28.5f},
        {28.5f, -9.5f},
        {28.5f, 9.5f},
        {28.5f, 28.5f}};
    float boxEast;
    float boxNorth;
    float boxSouth;
    float boxWest;
    const uint16_t buildingColors[8][2] = {
        {0xB5B6, 0x7BEF},
        {0xD69A, 0xFBE0},
        {0x6B4D, 0xC618},
        {0xA145, 0xFD20},
        {0x9CB2, 0x5D9B},
        {0xFBE0, 0xFD20},
        {0xC618, 0x9CB2},
        {0xA145, 0xFFE0}};
    int buildingCount;
    int buildingCapacity = 0;
    int roadSceneryCount = 0;
    int roadSceneryCapacity = 0;
    uint16_t *roadSceneryRefs = nullptr;
    PicoGTABuilding *buildings = nullptr; // heap array, allocated in create
    int buildingSpecCount;
#ifdef PICO_GTA_HAS_PSRAM
    PicoGTABuildingSpecPSRAM psramBuildingSpecs;
#else
    PicoGTABuildingSpecRAM *buildingSpecs = nullptr;
#endif
    PicoGTABuildingModels buildingModels;
    bool geometryError;
    Level *level;
    PicoGTAMap map;
    PicoGTARoad road;

    struct RoadSceneryBounds
    {
        float minX;
        float maxX;
        float minZ;
        float maxZ;
    };

    bool buildingIntersectsHill(const PicoGTAMap &map, float x, float z,
                                float width, float depth) const;
    RoadSceneryBounds getRoadSceneryBounds(int axis, int line, int segment,
                                           const PicoGTAMap::RoadProfile &profile,
                                           int part) const;
};