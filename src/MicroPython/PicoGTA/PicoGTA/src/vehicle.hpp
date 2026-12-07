#pragma once
#include "pico-game-engine/engine/entity.hpp"

class PicoGTA;

enum VehicleRole
{
    VEHICLE_PLAYER_CAR,
    VEHICLE_TRAFFIC,
    VEHICLE_REMOTE_CAR
};

enum VehicleModel
{
    VEHICLE_MODEL_SEDAN,
    VEHICLE_MODEL_SPORT,
    VEHICLE_MODEL_PICKUP,
    VEHICLE_MODEL_VAN,
    VEHICLE_MODEL_COUNT
};

enum
{
    VEHICLE_TEXTURE_VARIANT_COUNT = 4
};

struct VehicleAssetPaths
{
    const char *meshPath;
    const char *uvPath;
    const char *texturePaths[VEHICLE_TEXTURE_VARIANT_COUNT];
};

class Sprite3D;

class Vehicle : public Entity
{
public:
    static constexpr float VEHICLE_WIDTH = 2.15f;
    static constexpr float VEHICLE_LENGTH = 4.0f;
    static constexpr float VEHICLE_HEIGHT = 2.15f;

    static const VehicleAssetPaths &getAssetPaths(VehicleModel model);

    Vehicle(PicoGTA *city, const char *name, Vector position, uint16_t color,
            VehicleRole role, VehicleModel model = VEHICLE_MODEL_SEDAN,
            int textureVariant = 0);
    ~Vehicle() override;

    VehicleRole getRole() const { return role; }
    int getTrafficAxis() const { return trafficAxis; }
    int getTrafficDirection() const { return trafficDirection; }
    int getTrafficIndex() const { return trafficIndex; }
    int getTrafficLine() const { return trafficLine; }
    float getTrafficSpeed() const { return speed; }
    int getTurnCount() const { return turnCount; }
    void render(Draw *draw, Game *game) override;
    void setFacingDirection(float directionX, float directionZ);
    void setTrafficDirection(int direction) { trafficDirection = direction; }
    void setTrafficSpeed(float trafficSpeed) { speed = trafficSpeed; }
    void setTarget(float x, float z)
    {
        end_position.x = x;
        end_position.y = z;
    }
    void setTurnCount(int count) { turnCount = count; }
    void setTrafficState(int index, int axis, int line, int direction, float speed);
    void update(Game *game) override;

private:
    static VehicleModel normalizeModel(VehicleModel model);
    static int normalizeTextureVariant(int textureVariant);
    void releaseTextureSources();

    PicoGTA *city;
    VehicleRole role;
    VehicleModel assetModel;
    int assetTextureVariant;
    Sprite3D *textureSources[VEHICLE_TEXTURE_VARIANT_COUNT] = {};
    int trafficAxis;
    int trafficDirection;
    int trafficIndex;
    int trafficLine;
    int turnCount;
};