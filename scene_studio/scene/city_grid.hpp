// Grid addresses and road paths shared by the editor and exported C++ scenes.
#ifndef PICO_STUDIO_CITY_GRID_HPP
#define PICO_STUDIO_CITY_GRID_HPP
#include <cmath>
#include <cstdint>

namespace pico_studio {
enum class GridKind { Road, Lot };
enum class RoadShape { Automatic, Straight, BendPositive, BendNegative, Hill };
struct CityPlacement {
    GridKind kind;
    int col, row;
    int index; // Road axis (0 along Z, 1 along X), or building slot 0–19.
    int choice = 0; // Automatic, or an explicit road shape / building model.

    bool sameAddress(const CityPlacement &other) const {
        return kind == other.kind && col == other.col && row == other.row && index == other.index;
    }
    bool valid() const {
        if (kind == GridKind::Lot)
            return col >= -5 && col < 5 && row >= -5 && row < 5 &&
                   index >= 0 && index < 20 && choice >= 0 && choice <= 5;
        return (index == 0 || index == 1) && col >= -5 && col <= (index == 0 ? 5 : 4) &&
               row >= -5 && row <= (index == 1 ? 5 : 4) && choice >= 0 && choice <= 4;
    }
};
inline uint32_t cityCellHash(int col, int row, int salt) {
    return ((uint32_t(col) * 73856093u) ^ (uint32_t(row) * 19349663u) ^
            (uint32_t(salt) * 83492791u)) & 0x7fffffffu;
}
inline RoadShape roadShape(const CityPlacement &p) {
    if (p.choice) return static_cast<RoadShape>(p.choice);
    const auto hash = p.index == 0 ? cityCellHash(p.col, p.row, 17) : cityCellHash(p.row, p.col, 19);
    if (hash % 12 < 8) return RoadShape::Straight;
    if (hash % 12 >= 10) return RoadShape::Hill;
    return hash & 0x100u ? RoadShape::BendPositive : RoadShape::BendNegative;
}
struct RoadSample {
    float x, z, elevation, tangentX, tangentZ, grade;
};
// Progress runs from the lower-coordinate intersection (0) to the next (1).
// Lane offset is measured in world units on the cross-street axis.
inline bool sampleRoad(const CityPlacement &p, float progress, float lane, RoadSample &out) {
    if (p.kind != GridKind::Road || !p.valid() || !(progress >= 0 && progress <= 1)) return false;
    constexpr float pi = 3.14159265359f;
    const auto shape = roadShape(p);
    const float wave = std::sin(pi * progress);
    const float slope = pi * std::sin(2 * pi * progress) / 84;
    const float bend = shape == RoadShape::BendPositive ? 2.5f : shape == RoadShape::BendNegative ? -2.5f : 0;
    const float hill = shape == RoadShape::Hill ? 4.2f : 0;
    const float across = lane + bend * wave * wave;
    out = {84*p.col + (p.index == 0 ? across : 84*progress),
           84*p.row + (p.index == 1 ? across : 84*progress), hill*wave*wave,
           p.index == 0 ? bend*slope : 1, p.index == 1 ? bend*slope : 1, hill*slope};
    return true;
}
}
#endif
