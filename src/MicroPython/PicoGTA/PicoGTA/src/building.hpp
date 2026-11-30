#pragma once

#include <stdint.h>
#include "pico-game-engine/engine/entity.hpp"

typedef enum
{
    BUILDING_TYPE_HOUSE,
    BUILDING_TYPE_SHOP,
    BUILDING_TYPE_OFFICE,
    BUILDING_TYPE_WAREHOUSE,
    BUILDING_TYPE_GARAGE
} BuildingType;

class Level;
class Building;

// One mesh/texture set per building type, shared by every building.
// A building reshapes the type's scratch sprite right before drawing it.
class BuildingModels
{
public:
    static constexpr int TYPE_COUNT = 5;
    static constexpr int VARIANT_COUNT = 3;
    static constexpr uint16_t OFFICE_VARIANT_COLORS[BuildingModels::VARIANT_COUNT] = {
        0x7BCF, 0xC594, 0x9B6B};

    static constexpr uint16_t TEXTURE_VARIANT_TINTS[BuildingModels::TYPE_COUNT][BuildingModels::VARIANT_COUNT] = {
        {0xFFFF, 0xFEF6, 0xB5DF}, // house
        {0xE48E, 0xA34E, 0xC67F}, // shop: orange-brown, dark brown, gray
        {0xFFFF, 0xFEF6, 0xFCDC}, // office (unused, vertex colored)
        {0xFFFF, 0xB5DF, 0xFEF6}, // warehouse
        {0xFFFF, 0xA59F, 0xB756}  // garage: gray, blue, green
    };

    BuildingModels();
    ~BuildingModels();

    bool load(Level *level);
    void release();
    void draw(const Building &building, Draw *draw, Game *game);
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
    bool reshape(Model &model, const Building &building);
    void rotateTriangle(Triangle3D &t, uint8_t facing);
    bool cameraView(Game *game, Vector &position, Vector &direction, float &height) const;

    Level *level;
    Model models[TYPE_COUNT];
};

class Building : public Entity
{
public:
    Building();
    Building(float x, float z, float width, float depth, bool isHouse);
    Building(float x, float z, float width, float depth, float height, BuildingType type);
    ~Building() override;

    bool isEnterable;
    BuildingModels *models;
    uint8_t variant;
    uint8_t facing; // door side: 0 = +z, 1 = +x, 2 = -z, 3 = -x
    float halfDepth;
    float halfWidth;
    float height;
    bool isHouse;
    BuildingType type;

    bool contains(float x, float z, float padding = 0.0f) const;
    static CallbackEntityEntityGame collisionCallbackRegistration();
    static void collisionCallback(Entity *buildingEntity, Entity *other,
                                  Game *game, void *context);
    void collision(Entity *other, Game *game) override;
    static const char *getMeshPath(BuildingType type);
    static const char *getTexturePath(BuildingType type);
    static const char *getUVPath(BuildingType type);
    void render(Draw *draw, Game *game) override;
    bool isInside(float pointX, float pointZ) const;
    bool isDoorApproach(float pointX, float pointZ) const;
    bool doorCrossing(float aX, float aZ, float bX, float bZ) const;
    bool intersectsSegment(float x0, float z0, float x1, float z1) const;
    bool walkPassable(float pointX, float pointZ,
                      float fromX, float fromZ) const;
};
