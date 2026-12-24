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
    // One shared source per state for all 4 lights per intersection;
    // retained for the process lifetime so lights can shareTexture() it.
    static Sprite3D *sources[3] = {};
    if (sources[state])
        return sources[state];
    static const char *paths[3] = {
        ASSETS_FOLDER "/traffic-light-red.rgb565",
        ASSETS_FOLDER "/traffic-light-yellow.rgb565",
        ASSETS_FOLDER "/traffic-light-green.rgb565",
    };
    sources[state] = ENGINE_MEM_NEW Sprite3D();
    if (!sources[state] ||
        !sources[state]->fromTexturePath(paths[state], 64, 64))
    {
        ENGINE_LOG_INFO("[PicoGTATrafficLight] Failed to load texture: %s\n",
                        paths[state]);
        if (sources[state])
        {
            ENGINE_MEM_DELETE sources[state];
            sources[state] = nullptr;
        }
        return nullptr;
    }
    return sources[state];
}

void PicoGTATrafficLight::applyStateTexture(PicoGTATrafficLightState state)
{
    Sprite3D *source = sharedTextureSource(state);
    if (!sprite_3d || !source)
        return;
    if (!sprite_3d->shareTexture(source))
    {
        ENGINE_LOG_INFO("[PicoGTATrafficLight] Failed to apply %d texture\n",
                        (int)state);
    }
}

PicoGTATrafficLight::PicoGTATrafficLight(PicoGTA *city, Vector position,
                                         int intersectionX, int intersectionZ,
                                         int axis, float facingRotation)
    : Entity("TrafficLight", ENTITY_3D_SPRITE, position,
             Vector(WIDTH, HEIGHT, DEPTH), nullptr, nullptr, nullptr,
             CallbackEntityGame(), CallbackEntityGame(), CallbackEntityGame(),
             CallbackEntityDrawGame(), CallbackEntityEntityGame(), false,
             SPRITE_3D_CUSTOM, 0x0000),
      city(city),
      intersectionX(intersectionX),
      intersectionZ(intersectionZ),
      axis(axis),
      displayedState(PICO_GTA_TRAFFIC_LIGHT_RED)
{
    axis = axis == 1 ? 1 : 0;
    Sprite3D *mesh = ENGINE_MEM_NEW Sprite3D();
    if (!mesh)
    {
        ENGINE_LOG_INFO("[PicoGTATrafficLight] Failed to create Sprite3D\n");
        return;
    }
    if (!mesh->fromPath(ASSETS_FOLDER "/traffic-light.sprite3d", false))
    {
        ENGINE_LOG_INFO("[PicoGTATrafficLight] Failed to load mesh\n");
        ENGINE_MEM_DELETE mesh;
        return;
    }
    if (!mesh->fromUVPath(ASSETS_FOLDER "/traffic-light.uv"))
    {
        ENGINE_LOG_INFO("[PicoGTATrafficLight] Failed to load UV map\n");
        ENGINE_MEM_DELETE mesh;
        return;
    }

    if (!mesh->shareTexture(sharedTextureSource(PICO_GTA_TRAFFIC_LIGHT_RED)))
    {
        ENGINE_LOG_INFO("[PicoGTATrafficLight] Failed to apply red texture\n");
        ENGINE_MEM_DELETE mesh;
        return;
    }
    mesh->setDepthSortEnabled(false);
    mesh->setWireframe(false);
    mesh->setPosition(position);
    sprite_3d = mesh;
    sprite_3d_type = SPRITE_3D_CUSTOM;
    // Face the approaching driver: rotation maps to (sin, -cos) in (x, z).
    direction.x = sinf(facingRotation);
    direction.y = -cosf(facingRotation);
    plane.x = -0.72f;
    plane.y = 0.0f;
    set3DSpriteRotation(facingRotation);
    is_visible = true;
}

PicoGTATrafficLight::~PicoGTATrafficLight()
{
    if (sprite_3d != nullptr)
    {
        ENGINE_MEM_DELETE sprite_3d;
        sprite_3d = nullptr;
    }
    // Shared texture sources are retained process-wide.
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
    const PicoGTATrafficLightState state =
        stateForAxis(intersectionX, intersectionZ, axis, city->getFrameClock());
    if (state != displayedState)
    {
        displayedState = state;
        applyStateTexture(state);
    }
    const PicoGTAPlayer *player = city->getPlayer();
    if (player)
    {
        const float dx = position.x - player->position.x;
        const float dz = position.y - player->position.y;
        is_visible = dx * dx + dz * dz <= 60.0f * 60.0f;
    }
}
