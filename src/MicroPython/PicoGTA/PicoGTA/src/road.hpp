#pragma once

#include "map.hpp"

class Vector;
class Camera;
class Draw;
class Game;
class Level;
class Sprite3D;

struct PicoGTARoadLocation
{
    float x = 0.0f;
    float z = 0.0f;
    float height = 0.0f;
    float gradeX = 0.0f;
    float gradeZ = 0.0f;
    float tangentX = 0.0f;
    float tangentZ = 1.0f;
    PicoGTAMap::RoadSegmentType type = PicoGTAMap::RoadSegmentType::STRAIGHT;
    int8_t bendDirection = 1;
};

class PicoGTARoad
{
public:
    using HillShadowCallback = void (*)(void *, Draw *, const Camera &, const Sprite3D &,
                                        const Vector &, const Vector &);
    HillShadowCallback hillShadows = nullptr;
    void *shadowContext = nullptr;

    static constexpr int HILL_PARTS = 4;
    static int worldPartForAxis(int axis, int localPart)
    {
        // A 90-degree Y rotation maps local +Z toward world -X.
        return axis == 1 ? HILL_PARTS - 1 - localPart : localPart;
    }

    bool load(Level *level);
    void release();
    bool isLoaded() const;
    bool samplePath(const PicoGTAMap &map, int axis, int line, float along,
                    float lateralOffset, PicoGTARoadLocation &out) const;
    bool surfaceAt(const PicoGTAMap &map, float x, float z, PicoGTARoadLocation &out) const;
    float gradeAt(const PicoGTAMap &map, float x, float z,
                  float directionX, float directionZ) const;
    void render(const PicoGTAMap &map, Draw *draw, Game *game,
                const Camera &camera, bool drawShadow) const;
    void renderSegment(const PicoGTAMap &map, int axis, int line, int segment,
                       Draw *draw, Game *game, const Camera &camera,
                       bool drawShadow) const;
    void renderSegmentPart(const PicoGTAMap &map, int axis, int line, int segment,
                           int part, Draw *draw, Game *game,
                           const Camera &camera, bool drawShadow) const;

private:
    Sprite3D *templates[2] = {nullptr, nullptr};
    Sprite3D *hillParts[HILL_PARTS] = {};
    Level *level = nullptr;
};
