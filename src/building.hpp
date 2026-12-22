#pragma once

#include <stdint.h>
#include "pico-game-engine/engine/vector.hpp"

typedef enum
{
    PICO_GTA_BUILDING_TYPE_HOUSE,
    PICO_GTA_BUILDING_TYPE_SHOP,
    PICO_GTA_BUILDING_TYPE_OFFICE,
    PICO_GTA_BUILDING_TYPE_WAREHOUSE,
    PICO_GTA_BUILDING_TYPE_GARAGE
} PicoGTABuildingType;

class Camera;
class Draw;
class Game;
class Level;
class Sprite3D;
class Triangle3D;
class PicoGTABuilding;

// One mesh/texture set per building type, shared by every building.
// A building reshapes the type's scratch sprite right before drawing it.
class PicoGTABuildingModels
{
public:
    static constexpr int TYPE_COUNT = 5;
    static constexpr int VARIANT_COUNT = 3;
    static constexpr uint16_t OFFICE_VARIANT_COLORS[PicoGTABuildingModels::VARIANT_COUNT] = {
        0x7BCF, 0xC594, 0x9B6B};

    static constexpr uint16_t TEXTURE_VARIANT_TINTS[PicoGTABuildingModels::TYPE_COUNT][PicoGTABuildingModels::VARIANT_COUNT] = {
        {0xFFFF, 0xFEF6, 0xB5DF}, // house
        {0xE48E, 0xA34E, 0xC67F}, // shop: orange-brown, dark brown, gray
        {0xFFFF, 0xFEF6, 0xFCDC}, // office (unused, vertex colored)
        {0xFFFF, 0xB5DF, 0xFEF6}, // warehouse
        {0xFFFF, 0xA59F, 0xB756}  // garage: gray, blue, green
    };

    PicoGTABuildingModels();
    ~PicoGTABuildingModels();

    bool load(Level *level);
    void release();
    void draw(const PicoGTABuilding &building, const Camera &camera, Draw *draw, Game *game,
              float groundHeight = 0.0f);
    static bool boundsMayBeVisible(const Vector &minimum, const Vector &maximum,
                                   const Vector &cameraPosition, const Vector &cameraDirection,
                                   float cameraHeight, const Vector &screen,
                                   bool drawShadow, const Vector &light);

private:
    struct Model
    {
        Sprite3D *unit = nullptr;
        Sprite3D *scratch = nullptr;
        bool shaped = false;
        float width = 0.0f;
        float height = 0.0f;
        float depth = 0.0f;
        uint8_t variant = 0;
        uint8_t facing = 0;
    };

    bool loadModel(int type);
    bool reshape(Model &model, const PicoGTABuilding &building);
    void rotateTriangle(Triangle3D &t, uint8_t facing);

    Level *level;
    Model models[TYPE_COUNT];
};

class PicoGTABuilding
{
public:
    float x;
    float z;
    bool isEnterable;
    uint8_t variant;
    uint8_t facing; // door side: 0 = +z, 1 = +x, 2 = -z, 3 = -x
    float halfDepth;
    float halfWidth;
    float height;
    bool isHouse;
    PicoGTABuildingType type;

    PicoGTABuilding();
    PicoGTABuilding(float x, float z, float width, float depth, bool isHouse);
    PicoGTABuilding(float x, float z, float width, float depth, float height, PicoGTABuildingType type);

    bool contains(float px, float pz, float padding = 0.0f) const;
    static const char *getMeshPath(PicoGTABuildingType type);
    static const char *getTexturePath(PicoGTABuildingType type);
    static const char *getUVPath(PicoGTABuildingType type);
    bool isInside(float pointX, float pointZ) const;
    bool isDoorApproach(float pointX, float pointZ) const;
    bool doorCrossing(float aX, float aZ, float bX, float bZ) const;
    bool intersectsSegment(float x0, float z0, float x1, float z1) const;
    bool walkPassable(float pointX, float pointZ,
                      float fromX, float fromZ) const;
};
