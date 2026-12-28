#pragma once
#include "pico-game-engine/engine/entity.hpp"

class PicoGTA;
class Sprite3D;

enum PicoGTATrafficLightState
{
    PICO_GTA_TRAFFIC_LIGHT_RED = 0,
    PICO_GTA_TRAFFIC_LIGHT_YELLOW = 1,
    PICO_GTA_TRAFFIC_LIGHT_GREEN = 2
};

class PicoGTATrafficLight : public Entity
{
public:
    // Road half-width (2.75) + car half-length (2.0) + clearance (0.75):
    // the front bumper stays behind the perpendicular road's edge.
    static constexpr float STOP_DISTANCE = 5.5f;
    static constexpr int CYCLE_FRAMES = 210;
    static constexpr int GREEN_FRAMES = 80;
    static constexpr int YELLOW_FRAMES = 15;
    static constexpr int ALL_RED_FRAMES = 10;

    static PicoGTATrafficLightState stateForAxis(int intersectionX, int intersectionZ,
                                                 int axis, uint32_t frame);
    static bool isStopState(PicoGTATrafficLightState state)
    {
        return state == PICO_GTA_TRAFFIC_LIGHT_RED;
    }

    // Lights beyond this distance from the player are never drawn.
    static constexpr float VIEW_DISTANCE = 60.0f;

    PicoGTATrafficLight(PicoGTA *city, int axis, float facingRotation);
    ~PicoGTATrafficLight() override;

    // Move this pooled light to an intersection.
    void place(int intersectionX, int intersectionZ, float x, float z);
    // Take this pooled light out of the world.
    void unplace();
    bool isPlacedAt(int x, int z) const
    {
        return placed && intersectionX == x && intersectionZ == z;
    }

    int getIntersectionX() const { return intersectionX; }
    int getIntersectionZ() const { return intersectionZ; }
    int getAxis() const { return axis; }
    PicoGTATrafficLightState getDisplayedState() const { return displayedState; }
    PicoGTATrafficLightState getStateForAxis(int axis, uint32_t frame) const
    {
        return stateForAxis(intersectionX, intersectionZ, axis, frame);
    }
    void render(Draw *draw, Game *game) override;
    void update(Game *game) override;
    void update3DSpritePosition() override;

private:
    static int phaseFor(int intersectionX, int intersectionZ, uint32_t frame);
    Sprite3D *sharedTextureSource(PicoGTATrafficLightState state);
    Sprite3D *sharedModel();

    PicoGTA *city;
    int intersectionX;
    int intersectionZ;
    int axis;
    PicoGTATrafficLightState displayedState;
    bool placed;
};
