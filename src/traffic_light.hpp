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
    static constexpr float WIDTH = 0.56f;
    static constexpr float HEIGHT = 4.55f;
    static constexpr float DEPTH = 0.36f;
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

    PicoGTATrafficLight(PicoGTA *city, Vector position, int intersectionX,
                        int intersectionZ, int axis, float facingRotation);
    ~PicoGTATrafficLight() override;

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

private:
    static int phaseFor(int intersectionX, int intersectionZ, uint32_t frame);
    static Sprite3D *sharedTextureSource(PicoGTATrafficLightState state);
    void applyStateTexture(PicoGTATrafficLightState state);

    PicoGTA *city;
    int intersectionX;
    int intersectionZ;
    int axis;
    PicoGTATrafficLightState displayedState;
};
