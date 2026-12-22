#include "map.hpp"
#include <math.h>

PicoGTAMap::PicoGTAMap() : randomSeed(0x5A3C1D7u)
{
}

uint32_t PicoGTAMap::cellHash(int col, int row, int salt) const
{
    const uint32_t value =
        ((uint32_t)col * 73856093u) ^
        ((uint32_t)row * 19349663u) ^
        ((uint32_t)salt * 83492791u);
    return value & 0x7FFFFFFFu;
}

uint32_t PicoGTAMap::nextRandom(uint32_t limit)
{
    if (limit == 0)
        return 0;
    randomSeed = (randomSeed * 1103515245u + 12345u) & 0x7FFFFFFFu;
    return randomSeed % limit;
}

void PicoGTAMap::seedRandom(uint32_t seed)
{
    randomSeed = seed & 0x7FFFFFFFu;
}

int PicoGTAMap::gridIndex(float position, float spacing, int limit) const
{
    if (spacing <= 0.0f)
        return 0;
    int index = (int)floorf(position / spacing);
    if (index < -limit)
        index = -limit;
    else if (index > limit)
        index = limit;
    return index;
}

bool PicoGTAMap::roadProfile(int axis, int line, int segment, float progress,
                      RoadProfile &out) const
{
    if ((axis != 0 && axis != 1) ||
        line < -ROAD_GRID_LIMIT || line > ROAD_GRID_LIMIT ||
        segment < -ROAD_GRID_LIMIT || segment >= ROAD_GRID_LIMIT)
        return false;

    const uint32_t hash = cellHash(line, segment, axis == 0 ? 17 : 19);
    const uint32_t kind = hash % 12u;
    out = RoadProfile();
    if (kind >= 8u && kind < 10u)
        out.type = RoadSegmentType::BEND;
    else if (kind >= 10u)
        out.type = RoadSegmentType::HILL;
    out.bendDirection = (hash & 0x100u) != 0u ? 1 : -1;

    if (out.type == RoadSegmentType::STRAIGHT)
        return true;

    if (progress < 0.0f)
        progress = 0.0f;
    else if (progress > 1.0f)
        progress = 1.0f;

    const float pi = 3.14159265358979323846f;
    const float envelope = sinf(pi * progress);
    const float derivative = pi * sinf(2.0f * pi * progress);
    if (out.type == RoadSegmentType::BEND)
    {
        const float direction = (float)out.bendDirection;
        out.lateralOffset = direction * ROAD_BEND_AMPLITUDE *
                            envelope * envelope;
        out.lateralDerivative = direction * ROAD_BEND_AMPLITUDE * derivative;
    }
    else
    {
        out.elevation = ROAD_HILL_HEIGHT * envelope * envelope;
        out.elevationDerivative = ROAD_HILL_HEIGHT * derivative;
    }

    return true;
}