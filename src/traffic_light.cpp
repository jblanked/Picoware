#include "traffic_light.hpp"
#include "game.hpp"
#include "pico-game-engine/engine/sprite3d.hpp"
#include <math.h>

int PicoGTATrafficLight::phaseFor(int intersectionX, int intersectionZ, uint32_t frame)
{
    const int offset = ((intersectionX + PicoGTAMap::ROAD_GRID_LIMIT) * 9 +
                        (intersectionZ + PicoGTAMap::ROAD_GRID_LIMIT) + 1) *
                       37;
    return (int)((frame + (uint32_t)offset) % (uint32_t)CYCLE_FRAMES);
}

PicoGTATrafficLightState PicoGTATrafficLight::stateForAxis(
    int intersectionX, int intersectionZ, int axis, uint32_t frame)
{
    const int phase = phaseFor(intersectionX, intersectionZ, frame);
    const int nsEnd = GREEN_FRAMES + YELLOW_FRAMES;
    const int ewStart = nsEnd + ALL_RED_FRAMES;
    const int ewGreenEnd = ewStart + GREEN_FRAMES;
    const int ewYellowEnd = ewGreenEnd + YELLOW_FRAMES;
    if (axis == 1)
    {
        if (phase >= ewStart && phase < ewGreenEnd)
            return PICO_GTA_TRAFFIC_LIGHT_GREEN;
        if (phase >= ewGreenEnd && phase < ewYellowEnd)
            return PICO_GTA_TRAFFIC_LIGHT_YELLOW;
        return PICO_GTA_TRAFFIC_LIGHT_RED;
    }
    if (phase < GREEN_FRAMES)
        return PICO_GTA_TRAFFIC_LIGHT_GREEN;
    if (phase < nsEnd)
        return PICO_GTA_TRAFFIC_LIGHT_YELLOW;
    return PICO_GTA_TRAFFIC_LIGHT_RED;
}

Sprite3D *PicoGTATrafficLight::sharedTextureSource(PicoGTATrafficLightState state)
{
    if (!city)
        return nullptr;
    // One shared source per state, owned by PicoGTA so it stays
    // reachable; statics are not GC roots on device.
    if (city->trafficLightTextures[state])
        return city->trafficLightTextures[state];
    static const char *paths[3] = {
        ASSETS_FOLDER "/traffic-light-red.rgb565",
        ASSETS_FOLDER "/traffic-light-yellow.rgb565",
        ASSETS_FOLDER "/traffic-light-green.rgb565",
    };
    Sprite3D *source = ENGINE_MEM_NEW Sprite3D();
    if (!source || !source->fromTexturePath(paths[state], 64, 64))
    {
        ENGINE_LOG_INFO("[PicoGTATrafficLight] Failed to load texture: %s\n",
                        paths[state]);
        if (source)
            ENGINE_MEM_DELETE source;
        return nullptr;
    }
    city->trafficLightTextures[state] = source;
    return source;
}

Sprite3D *PicoGTATrafficLight::sharedModel()
{
    if (!city)
        return nullptr;
    // One mesh and UV map for every light, owned by PicoGTA. Each light
    // binds its own position, rotation and texture just before drawing.
    if (city->trafficLightModel)
        return city->trafficLightModel;
    Sprite3D *mesh = ENGINE_MEM_NEW Sprite3D();
    if (!mesh || !mesh->fromPath(ASSETS_FOLDER "/traffic-light.sprite3d", false) ||
        !mesh->fromUVPath(ASSETS_FOLDER "/traffic-light.uv") ||
        !mesh->shareTexture(sharedTextureSource(PICO_GTA_TRAFFIC_LIGHT_RED)))
    {
        ENGINE_LOG_INFO("[PicoGTATrafficLight] Failed to load model\n");
        if (mesh)
            ENGINE_MEM_DELETE mesh;
        return nullptr;
    }
    mesh->setDepthSortEnabled(false);
    mesh->setWireframe(false);
    city->trafficLightModel = mesh;
    // Load the other colours now: drawing must never wait for the SD card.
    sharedTextureSource(PICO_GTA_TRAFFIC_LIGHT_YELLOW);
    sharedTextureSource(PICO_GTA_TRAFFIC_LIGHT_GREEN);
    return mesh;
}

PicoGTATrafficLight::PicoGTATrafficLight(PicoGTA *city, int axis, float facingRotation)
    : Entity("TrafficLight", ENTITY_3D_SPRITE, Vector(0.0f, 0.0f),
             Vector(0.56f, 4.55f, 0.36f), nullptr, nullptr, nullptr,
             CallbackEntityGame(), CallbackEntityGame(), CallbackEntityGame(),
             CallbackEntityDrawGame(), CallbackEntityEntityGame(), false,
             SPRITE_3D_CUSTOM, 0x0000),
      city(city),
      intersectionX(0),
      intersectionZ(0),
      axis(axis == 1 ? 1 : 0),
      displayedState(PICO_GTA_TRAFFIC_LIGHT_RED),
      placed(false)
{
    is_visible = false;
    sprite_3d = sharedModel();
    if (!sprite_3d)
    {
        sprite_3d_type = SPRITE_3D_NONE;
        return;
    }
    sprite_3d_type = SPRITE_3D_CUSTOM;
    // Face the approaching driver: rotation maps to (sin, -cos) in (x, z).
    direction.x = sinf(facingRotation);
    direction.y = -cosf(facingRotation);
    plane.x = -0.72f;
    plane.y = 0.0f;
    set3DSpriteRotation(facingRotation);
}

PicoGTATrafficLight::~PicoGTATrafficLight()
{
    // The model and textures are shared and owned by PicoGTA.
    sprite_3d = nullptr;
    sprite_3d_type = SPRITE_3D_NONE;
}

void PicoGTATrafficLight::place(int newIntersectionX, int newIntersectionZ,
                                float x, float z)
{
    intersectionX = newIntersectionX;
    intersectionZ = newIntersectionZ;
    placed = true;
    position_set(x, z);
    aabb_dirty = true;
}

void PicoGTATrafficLight::unplace()
{
    placed = false;
    is_visible = false;
}

// Bind the shared model to this light
void PicoGTATrafficLight::update3DSpritePosition()
{
    if (!sprite_3d)
        return;
    sprite_3d->setPosition(position);
    sprite_3d->setRotation(sprite_rotation);
    Sprite3D *texture = city->trafficLightTextures[displayedState];
    if (texture)
        sprite_3d->shareTexture(texture);
}

void PicoGTATrafficLight::render(Draw *draw, Game *game)
{
    if (city)
        city->drawSupportingHill(*this, draw, game);
}

void PicoGTATrafficLight::update(Game *game)
{
    (void)game;
    if (!city)
        return;
    if (!placed)
        return;
    displayedState =
        stateForAxis(intersectionX, intersectionZ, axis, city->getFrameClock());
    const PicoGTAPlayer *player = city->getPlayer();
    if (player)
    {
        const float dx = position.x - player->position.x;
        const float dz = position.y - player->position.y;
        is_visible = dx * dx + dz * dz <= VIEW_DISTANCE * VIEW_DISTANCE;
    }
}
