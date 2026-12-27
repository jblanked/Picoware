#include "vehicle.hpp"
#include "game.hpp"
#include "pico-game-engine/engine/sprite3d.hpp"
#include <math.h>

PicoGTAVehicleModel PicoGTAVehicle::normalizeModel(PicoGTAVehicleModel model)
{
    const int index = static_cast<int>(model);
    return index >= 0 && index < PICO_GTA_VEHICLE_MODEL_COUNT
               ? static_cast<PicoGTAVehicleModel>(index)
               : PICO_GTA_VEHICLE_MODEL_SEDAN;
}

int PicoGTAVehicle::normalizeTextureVariant(int textureVariant)
{
    return textureVariant >= 0
               ? textureVariant % PICO_GTA_VEHICLE_TEXTURE_VARIANT_COUNT
               : 0;
}

const PicoGTAVehicleAssetPaths &PicoGTAVehicle::getAssetPaths(PicoGTAVehicleModel model)
{
    static const PicoGTAVehicleAssetPaths assets[PICO_GTA_VEHICLE_MODEL_COUNT] = {
        {
            ASSETS_FOLDER "/vehicle-sedan.sprite3d",
            ASSETS_FOLDER "/vehicle-sedan.uv",
            {
                ASSETS_FOLDER "/vehicle-sedan-ivory.rgb565",
                ASSETS_FOLDER "/vehicle-sedan-blue.rgb565",
                ASSETS_FOLDER "/vehicle-sedan-taxi.rgb565",
                ASSETS_FOLDER "/vehicle-sedan-red.rgb565",
            },
            64,
        },
        {
            ASSETS_FOLDER "/vehicle-sport.sprite3d",
            ASSETS_FOLDER "/vehicle-sport.uv",
            {
                ASSETS_FOLDER "/vehicle-sport-red.rgb565",
                ASSETS_FOLDER "/vehicle-sport-blue.rgb565",
                ASSETS_FOLDER "/vehicle-sport-yellow.rgb565",
                ASSETS_FOLDER "/vehicle-sport-green.rgb565",
            },
            64,
        },
        {
            ASSETS_FOLDER "/vehicle-pickup.sprite3d",
            ASSETS_FOLDER "/vehicle-pickup.uv",
            {
                ASSETS_FOLDER "/vehicle-pickup-white.rgb565",
                ASSETS_FOLDER "/vehicle-pickup-forest.rgb565",
                ASSETS_FOLDER "/vehicle-pickup-rust.rgb565",
                ASSETS_FOLDER "/vehicle-pickup-sand.rgb565",
            },
            64,
        },
        {
            ASSETS_FOLDER "/vehicle-van.sprite3d",
            ASSETS_FOLDER "/vehicle-van.uv",
            {
                ASSETS_FOLDER "/vehicle-van-white.rgb565",
                ASSETS_FOLDER "/vehicle-van-blue.rgb565",
                ASSETS_FOLDER "/vehicle-van-green.rgb565",
                ASSETS_FOLDER "/vehicle-van-orange.rgb565",
            },
            64,
        },
        {
            ASSETS_FOLDER "/vehicle-police-car.sprite3d",
            ASSETS_FOLDER "/vehicle-police-car.uv",
            {
                ASSETS_FOLDER "/vehicle-police-car-white.rgb565",
                ASSETS_FOLDER "/vehicle-police-car-black.rgb565",
                ASSETS_FOLDER "/vehicle-police-car-white.rgb565",
                ASSETS_FOLDER "/vehicle-police-car-black.rgb565",
            },
            128,
        },
        {
            ASSETS_FOLDER "/vehicle-police-suv.sprite3d",
            ASSETS_FOLDER "/vehicle-police-suv.uv",
            {
                ASSETS_FOLDER "/vehicle-police-suv-white.rgb565",
                ASSETS_FOLDER "/vehicle-police-suv-black.rgb565",
                ASSETS_FOLDER "/vehicle-police-suv-white.rgb565",
                ASSETS_FOLDER "/vehicle-police-suv-black.rgb565",
            },
            128,
        },
    };

    return assets[static_cast<int>(normalizeModel(model))];
}

void PicoGTAVehicle::releaseTextureSources()
{
    for (int i = 0; i < PICO_GTA_VEHICLE_TEXTURE_VARIANT_COUNT; ++i)
    {
        if (textureSources[i])
        {
            ENGINE_MEM_DELETE textureSources[i];
            textureSources[i] = nullptr;
        }
    }
}

PicoGTAVehicle::PicoGTAVehicle(PicoGTA *city, const char *vehicleName, Vector position,
                               uint16_t color, PicoGTAVehicleRole role, PicoGTAVehicleModel model,
                               int textureVariant)
    : Entity(vehicleName, ENTITY_ENEMY, position,
             Vector(PicoGTAVehicle::VEHICLE_WIDTH, PicoGTAVehicle::VEHICLE_HEIGHT, PicoGTAVehicle::VEHICLE_LENGTH),
             nullptr, nullptr, nullptr, CallbackEntityGame(), CallbackEntityGame(),
             CallbackEntityGame(), CallbackEntityDrawGame(), CallbackEntityEntityGame(),
             false, SPRITE_3D_CUSTOM, color),
      city(city),
      role(role),
      assetModel(normalizeModel(model)),
      assetTextureVariant(normalizeTextureVariant(textureVariant)),
      trafficAxis(0),
      trafficDirection(1),
      trafficIndex(-1),
      trafficLine(0),
      turnCount(0),
      stuckFrames(0)
{
    speed = 0.0f;

    Sprite3D *mesh = ENGINE_MEM_NEW Sprite3D();
    if (!mesh)
    {
        ENGINE_LOG_INFO("[PicoGTAVehicle:PicoGTAVehicle] Failed to create Sprite3D\n");
        return;
    }

    const PicoGTAVehicleAssetPaths &asset = getAssetPaths(assetModel);
    if (!mesh->fromPath(asset.meshPath, false))
    {
        ENGINE_LOG_INFO("[PicoGTAVehicle:PicoGTAVehicle] Failed to load vehicle mesh: %s\n", asset.meshPath);
        ENGINE_MEM_DELETE mesh;
        return;
    }
    if (!mesh->fromUVPath(asset.uvPath))
    {
        ENGINE_LOG_INFO("[PicoGTAVehicle:PicoGTAVehicle] Failed to load vehicle UV map: %s\n", asset.uvPath);
        ENGINE_MEM_DELETE mesh;
        return;
    }

    Sprite3D *&texture = textureSources[assetTextureVariant];
    texture = ENGINE_MEM_NEW Sprite3D();
    if (!texture)
    {
        ENGINE_LOG_INFO("[PicoGTAVehicle:PicoGTAVehicle] Failed to create vehicle texture\n");
        ENGINE_MEM_DELETE mesh;
        return;
    }
    const char *texturePath = asset.texturePaths[assetTextureVariant];
    if (!texture->fromTexturePath(texturePath, asset.textureSize, asset.textureSize))
    {
        ENGINE_LOG_INFO("[PicoGTAVehicle:PicoGTAVehicle] Failed to load vehicle texture: %s\n", texturePath);
        ENGINE_MEM_DELETE texture;
        texture = nullptr;
        ENGINE_MEM_DELETE mesh;
        return;
    }
    if (!mesh->shareTexture(texture))
    {
        ENGINE_LOG_INFO("[PicoGTAVehicle:PicoGTAVehicle] Failed to apply vehicle texture\n");
        ENGINE_MEM_DELETE mesh;
        releaseTextureSources();
        return;
    }

    mesh->setDepthSortEnabled(true);
    mesh->setWireframe(false);
    mesh->setPosition(position);
    sprite_3d = mesh;
    sprite_3d_type = SPRITE_3D_CUSTOM;
    direction.x = 0.0f;
    direction.y = 1.0f;
    plane.x = -0.72f;
    plane.y = 0.0f;
}

PicoGTAVehicle::~PicoGTAVehicle()
{
    if (sprite_3d != nullptr)
    {
        ENGINE_MEM_DELETE sprite_3d;
        sprite_3d = nullptr;
    }
    releaseTextureSources();
}

void PicoGTAVehicle::render(Draw *draw, Game *game)
{
    if (city)
        city->drawSupportingHill(*this, draw, game);
    if (role == PICO_GTA_VEHICLE_PLAYER_CAR && city)
        city->drawHud(draw);
}

void PicoGTAVehicle::setFacingDirection(float directionX, float directionZ)
{
    // PicoGTAVehicle meshes face local -Z.
    set3DSpriteRotation(atan2f(directionX, -directionZ));
}

void PicoGTAVehicle::update(Game *game)
{
    (void)game;
    if ((role == PICO_GTA_VEHICLE_TRAFFIC || role == PICO_GTA_VEHICLE_POLICE) &&
        city)
        city->updateTraffic(this);
}

void PicoGTAVehicle::collision(Entity *other, Game *game)
{
    (void)game;
    // Overlap crash: respawn both.
    // Perpendicular or rear-end only.
    if ((role != PICO_GTA_VEHICLE_TRAFFIC && role != PICO_GTA_VEHICLE_POLICE) ||
        !city || !other || other->type != ENTITY_ENEMY)
        return;
    PicoGTAVehicle *otherCar = static_cast<PicoGTAVehicle *>(other);
    if (otherCar->role != PICO_GTA_VEHICLE_TRAFFIC &&
        otherCar->role != PICO_GTA_VEHICLE_POLICE)
        return;
    // Skip if already respawned.
    if (fabsf(position.x - otherCar->position.x) >= VEHICLE_LENGTH ||
        fabsf(position.y - otherCar->position.y) >= VEHICLE_LENGTH)
        return;
    if (otherCar->getTrafficAxis() == trafficAxis &&
        otherCar->getTrafficLine() == trafficLine &&
        otherCar->getTrafficDirection() == trafficDirection)
    {
        city->spawnTraffic(trafficIndex);
        city->spawnTraffic(otherCar->getTrafficIndex());
        return;
    }
    if (otherCar->getTrafficAxis() != trafficAxis)
    {
        city->spawnTraffic(trafficIndex);
        city->spawnTraffic(otherCar->getTrafficIndex());
    }
}

void PicoGTAVehicle::setTrafficState(int index, int axis, int line, int direction, float trafficSpeed)
{
    trafficIndex = index;
    trafficAxis = axis;
    trafficLine = line;
    trafficDirection = direction;
    speed = trafficSpeed;
}