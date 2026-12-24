#pragma once
#include "pico-game-engine/engine/entity.hpp"

class PicoGTA;

enum PicoGTAVehicleRole
{
    PICO_GTA_VEHICLE_PLAYER_CAR,
    PICO_GTA_VEHICLE_TRAFFIC,
    PICO_GTA_VEHICLE_REMOTE_CAR,
    PICO_GTA_VEHICLE_POLICE
};

enum PicoGTAVehicleModel
{
    PICO_GTA_VEHICLE_MODEL_SEDAN,
    PICO_GTA_VEHICLE_MODEL_SPORT,
    PICO_GTA_VEHICLE_MODEL_PICKUP,
    PICO_GTA_VEHICLE_MODEL_VAN,
    PICO_GTA_VEHICLE_MODEL_POLICE_CAR,
    PICO_GTA_VEHICLE_MODEL_POLICE_SUV,
    PICO_GTA_VEHICLE_MODEL_COUNT
};

enum
{
    PICO_GTA_VEHICLE_TEXTURE_VARIANT_COUNT = 4
};

struct PicoGTAVehicleAssetPaths
{
    const char *meshPath;
    const char *uvPath;
    const char *texturePaths[PICO_GTA_VEHICLE_TEXTURE_VARIANT_COUNT];
    uint16_t textureSize; // square atlas edge in pixels
};

class Sprite3D;

class PicoGTAVehicle : public Entity
{
public:
    static constexpr float VEHICLE_WIDTH = 2.15f;
    static constexpr float VEHICLE_LENGTH = 4.0f;
    static constexpr float VEHICLE_HEIGHT = 2.15f;

    static const PicoGTAVehicleAssetPaths &getAssetPaths(PicoGTAVehicleModel model);

    PicoGTAVehicle(PicoGTA *city, const char *name, Vector position, uint16_t color,
            PicoGTAVehicleRole role, PicoGTAVehicleModel model = PICO_GTA_VEHICLE_MODEL_SEDAN,
            int textureVariant = 0);
    ~PicoGTAVehicle() override;

    PicoGTAVehicleRole getRole() const { return role; }
    bool isPolice() const { return role == PICO_GTA_VEHICLE_POLICE; }
    int getTrafficAxis() const { return trafficAxis; }
    int getTrafficDirection() const { return trafficDirection; }
    int getTrafficIndex() const { return trafficIndex; }
    int getTrafficLine() const { return trafficLine; }
    float getTrafficSpeed() const { return speed; }
    int getTurnCount() const { return turnCount; }
    int getStuckFrames() const { return stuckFrames; }
    void setStuckFrames(int frames) { stuckFrames = frames > 0 ? frames : 0; }
    void render(Draw *draw, Game *game) override;
    void collision(Entity *other, Game *game) override;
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
    static PicoGTAVehicleModel normalizeModel(PicoGTAVehicleModel model);
    static int normalizeTextureVariant(int textureVariant);
    void releaseTextureSources();

    PicoGTA *city;
    PicoGTAVehicleRole role;
    PicoGTAVehicleModel assetModel;
    int assetTextureVariant;
    Sprite3D *textureSources[PICO_GTA_VEHICLE_TEXTURE_VARIANT_COUNT] = {};
    int trafficAxis;
    int trafficDirection;
    int trafficIndex;
    int trafficLine;
    int turnCount;
    int stuckFrames;
};