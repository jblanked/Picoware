#pragma once
#include <stdint.h>

class PicoGTAMap
{
public:
    enum class RoadSegmentType : uint8_t
    {
        STRAIGHT,
        BEND,
        HILL
    };

    struct RoadProfile
    {
        RoadSegmentType type = RoadSegmentType::STRAIGHT;
        float lateralOffset = 0.0f;
        float elevation = 0.0f;
        float lateralDerivative = 0.0f;
        float elevationDerivative = 0.0f;
        int8_t bendDirection = 1;
    };

    static constexpr int ROAD_GRID_LIMIT = 5;
    static constexpr int ROAD_PROFILE_STEPS = 20;
    static constexpr float ROAD_BEND_AMPLITUDE = 2.5f;
    static constexpr float ROAD_HILL_HEIGHT = 4.2f;
    static constexpr float ROAD_HILL_BANK_HALF_WIDTH = 18.0f;

    PicoGTAMap();

    uint32_t cellHash(int col, int row, int salt) const;
    int gridIndex(float position, float spacing, int limit) const;
    uint32_t nextRandom(uint32_t limit);
    bool roadProfile(int axis, int line, int segment, float progress,
                     RoadProfile &out) const;
    void seedRandom(uint32_t seed);

private:
    uint32_t randomSeed;
};