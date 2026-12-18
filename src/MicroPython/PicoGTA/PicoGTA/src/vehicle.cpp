#include "vehicle.hpp"
#include "game.hpp"
#include "pico-game-engine/engine/sprite3d.hpp"
#include <math.h>

VehicleModel Vehicle::normalizeModel(VehicleModel model)
{
    const int index = static_cast<int>(model);
    return index >= 0 && index < VEHICLE_MODEL_COUNT
               ? static_cast<VehicleModel>(index)
               : VEHICLE_MODEL_SEDAN;
}

int Vehicle::normalizeTextureVariant(int textureVariant)
{
    return textureVariant >= 0
               ? textureVariant % VEHICLE_TEXTURE_VARIANT_COUNT
               : 0;
}

const VehicleAssetPaths &Vehicle::getAssetPaths(VehicleModel model)
{
    static const VehicleAssetPaths assets[VEHICLE_MODEL_COUNT] = {
        {
            ASSETS_FOLDER "/vehicle-sedan.sprite3d",
            ASSETS_FOLDER "/vehicle-sedan.uv",
            {
                ASSETS_FOLDER "/vehicle-sedan-ivory.rgb565",
                ASSETS_FOLDER "/vehicle-sedan-blue.rgb565",
                ASSETS_FOLDER "/vehicle-sedan-taxi.rgb565",
                ASSETS_FOLDER "/vehicle-sedan-red.rgb565",
            },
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
        },
    };

    return assets[static_cast<int>(normalizeModel(model))];
}

void Vehicle::releaseTextureSources()
{
    for (int i = 0; i < VEHICLE_TEXTURE_VARIANT_COUNT; ++i)
    {
        if (textureSources[i])
        {
            ENGINE_MEM_DELETE textureSources[i];
            textureSources[i] = nullptr;
        }
    }
}

Vehicle::Vehicle(PicoGTA *city, const char *vehicleName, Vector position,
                 uint16_t color, VehicleRole role, VehicleModel model,
                 int textureVariant)
    : Entity(vehicleName, ENTITY_3D_SPRITE, position,
             Vector(Vehicle::VEHICLE_WIDTH, Vehicle::VEHICLE_HEIGHT, Vehicle::VEHICLE_LENGTH),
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
      turnCount(0)
{
    speed = 0.0f;

    Sprite3D *mesh = ENGINE_MEM_NEW Sprite3D();
    if (!mesh)
    {
        ENGINE_LOG_INFO("[Vehicle:Vehicle] Failed to create Sprite3D\n");
        return;
    }

    const VehicleAssetPaths &asset = getAssetPaths(assetModel);
    if (!mesh->fromPath(asset.meshPath, false))
    {
        ENGINE_LOG_INFO("[Vehicle:Vehicle] Failed to load vehicle mesh: %s\n", asset.meshPath);
        ENGINE_MEM_DELETE mesh;
        return;
    }
    if (!mesh->fromUVPath(asset.uvPath))
    {
        ENGINE_LOG_INFO("[Vehicle:Vehicle] Failed to load vehicle UV map: %s\n", asset.uvPath);
        ENGINE_MEM_DELETE mesh;
        return;
    }

    Sprite3D *&texture = textureSources[assetTextureVariant];
    texture = ENGINE_MEM_NEW Sprite3D();
    if (!texture)
    {
        ENGINE_LOG_INFO("[Vehicle:Vehicle] Failed to create vehicle texture\n");
        ENGINE_MEM_DELETE mesh;
        return;
    }
    const char *texturePath = asset.texturePaths[assetTextureVariant];
    if (!texture->fromTexturePath(texturePath, 64, 64))
    {
        ENGINE_LOG_INFO("[Vehicle:Vehicle] Failed to load vehicle texture: %s\n", texturePath);
        ENGINE_MEM_DELETE texture;
        texture = nullptr;
        ENGINE_MEM_DELETE mesh;
        return;
    }
    if (!mesh->shareTexture(texture))
    {
        ENGINE_LOG_INFO("[Vehicle:Vehicle] Failed to apply vehicle texture\n");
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

Vehicle::~Vehicle()
{
    if (sprite_3d != nullptr)
    {
        ENGINE_MEM_DELETE sprite_3d;
        sprite_3d = nullptr;
    }
    releaseTextureSources();
}

void Vehicle::render(Draw *draw, Game *game)
{
    if (city)
        city->drawSupportingHill(*this, draw, game);
    if (role == VEHICLE_PLAYER_CAR && city)
        city->drawHud(draw);
}

void Vehicle::setFacingDirection(float directionX, float directionZ)
{
    // Vehicle meshes face local -Z.
    set3DSpriteRotation(atan2f(directionX, -directionZ));
}

void Vehicle::update(Game *game)
{
    (void)game;
    if (role == VEHICLE_TRAFFIC && city)
        city->updateTraffic(this);
}

void Vehicle::setTrafficState(int index, int axis, int line, int direction, float trafficSpeed)
{
    trafficIndex = index;
    trafficAxis = axis;
    trafficLine = line;
    trafficDirection = direction;
    speed = trafficSpeed;
}