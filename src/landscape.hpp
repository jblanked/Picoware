#pragma once
#include "building.hpp"
#include "building_spec.hpp"
#include "general.hpp"
#include "map.hpp"
#include "pico-game-engine/engine/entity.hpp"
#include "pico-game-engine/engine/level.hpp"
#include "road.hpp"

class Landscape
{
public:
    static constexpr float BLOCK_CENTER = 42.0f;
    static constexpr float BLOCK_REACH = 40.0f;
    static constexpr float BUILDING_REACH = 8.0f;
    static constexpr float CAR_RADIUS = 0.72f;
    static constexpr float CHUNK_LAG = 12.0f;
#ifndef PICO_GTA_CITY_FIELD_OF_VIEW
    static constexpr float CITY_FIELD_OF_VIEW = 480.0f; // current maximum field of view
#else
    static constexpr float CITY_FIELD_OF_VIEW = PICO_GTA_CITY_FIELD_OF_VIEW <= 480.0f ? PICO_GTA_CITY_FIELD_OF_VIEW : 100.0f;
#endif
    static constexpr float MARK_HEIGHT = 0.10f;
    static constexpr float MARK_LENGTH = 2.6f;
    static constexpr float MARK_OFFSET = 7.0f;
    static constexpr float MARK_SPACING = 14.0f;
    static constexpr float MARK_WIDTH = 0.12f;
    static constexpr float ROAD_HEIGHT = 0.06f;
    static constexpr float ROAD_SEGMENT = 4.2f;
    static constexpr float ROAD_SPACING = 84.0f;
    static constexpr float ROAD_WIDTH = 5.5f;
    static constexpr float SCENE_ANCHOR_Z = -1000.0f;
    static constexpr float SIDEWALK_HEIGHT = 0.03f;
    static constexpr float SIDEWALK_OFFSET = 3.35f;
    static constexpr float SIDEWALK_SEGMENT = 6.0f;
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
        MAX_BUILDING_SPECS = 2048,
        MAX_BUILDINGS = 2048,
        MAX_ROAD_TRIANGLES = 24576
    };

    Landscape();

    bool addGroundRect(float x, float z, float width, float depth, float height,
                       uint16_t color, float segmentSize);
    bool blocked(float x, float z, bool isCar,
                 float fromX = 0.0f, float fromZ = 0.0f) const;
    void buildAround(float centerX, float centerZ);
    bool create(Level *level);
    bool crossesBuilding(float x0, float z0, float x1, float z1) const;
    const Building *getBuilding(int index) const;
    int getBuildingCount() const { return buildingCount; }
    bool hasGeometryError() const { return geometryError; }
    bool insideBuilding(float x, float z) const;
    void release();
    void update(const Entity *player);

private:
    struct RenderChunk
    {
        Sprite3D *mesh = nullptr;
        int col = 0;
        int row = 0;
        int slot = 0;
        Vector bounds_min;
        Vector bounds_max;
        bool cache_valid = false;
        bool bounds_valid = false;
        bool active = false;
    };

    void addBlock(int col, int row, float blockX, float blockZ,
                  float centerX, float centerZ);
    void addBlocks(float centerX, float centerZ);
    void addBuilding(const BuildingSpecRAM &spec);
    static void buildingCallback(int index, Draw *draw, Game *game,
                                 const Camera &camera, void *context);
    static void renderCallback(Entity *entity, Draw *draw, Game *game, void *context);
    void renderCity(Draw *draw, Game *game);
    bool boundsMayBeVisible(const Vector &minimum, const Vector &maximum,
                            const Vector &cameraPosition, const Vector &cameraDirection,
                            float cameraHeight, const Vector &screen, bool drawShadow) const;
    void addCarToMesh(float x, float sceneZ, uint16_t color);
    bool addCube(float x, float y, float z, float width, float height, float depth,
                 uint16_t color);
    bool addQuad(float x1, float y1, float z1, float x2, float y2, float z2,
                 float x3, float y3, float z3, float x4, float y4, float z4,
                 uint16_t color);
    bool addSquad(float x1, float y1, float z1, float x2, float y2, float z2,
                  float x3, float y3, float z3, float x4, float y4, float z4,
                  uint16_t color, bool bothSides);
    void addRoadLine(float line, float begin, float end, bool vertical);
    bool addSpace(uint16_t triangles);
    void addStreets();
    bool addTriangle(float x1, float y1, float z1, float x2, float y2, float z2,
                     float x3, float y3, float z3, uint16_t color);
    void includeActivePoint(float x, float y, float z);
    void addTree(float x, float z);
    void addWindow(float x, float y, float z, float halfWidth, float halfHeight);
    void buildGarage(float x, float z, float width, float depth, float height,
                     uint16_t wallColor);
    void buildHouse(float x, float z, float width, float depth, float height,
                    uint16_t wallColor, uint16_t roofColor);
    void fillCity(float centerX, float centerZ);
    bool loadBuildingSpec(uint16_t index, BuildingSpecRAM &out) const;
    float minFloat(float left, float right) const;
    bool storeBuildingSpec(uint16_t index, const BuildingSpecRAM &spec);

    float anchorX;
    float anchorZ;
    const float blockSlots[20][2] = {
        {-31.0f, -28.5f},
        {-31.0f, -9.5f},
        {-31.0f, 9.5f},
        {-31.0f, 28.5f},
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
        {31.0f, -28.5f},
        {31.0f, -9.5f},
        {31.0f, 9.5f},
        {31.0f, 28.5f}};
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
    Building *buildings = nullptr; // heap array, allocated in create
    int buildingSpecCount;
#ifdef ENGINE_USE_PSRAM
    BuildingSpecPSRAM psramBuildingSpecs;
#else
    BuildingSpecRAM buildingSpecs[MAX_BUILDING_SPECS];
#endif
    BuildingModels buildingModels;
    RenderChunk roadChunk;
    Sprite3D *activeMesh;
    uint16_t activeTriangleCapacity;
    uint16_t roadTriangleCapacity;
    bool activeBoundsActive;
    bool activeBoundsValid;
    Vector activeBoundsMin;
    Vector activeBoundsMax;
    Entity *city;
    bool geometryError;
    Level *level;
    Map map;
    Road road;
};