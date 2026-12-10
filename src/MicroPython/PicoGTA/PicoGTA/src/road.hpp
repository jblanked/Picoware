#pragma once

#include "map.hpp"

class Vector;
class Camera;
class Draw;
class Game;
class Level;
class Sprite3D;

struct RoadLocation
{
    float x = 0.0f;
    float z = 0.0f;
    float height = 0.0f;
    float gradeX = 0.0f;
    float gradeZ = 0.0f;
    float tangentX = 0.0f;
    float tangentZ = 1.0f;
    Map::RoadSegmentType type = Map::RoadSegmentType::STRAIGHT;
    int8_t bendDirection = 1;
};

class Road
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
    bool samplePath(const Map &map, int axis, int line, float along,
                    float lateralOffset, RoadLocation &out) const;
    bool surfaceAt(const Map &map, float x, float z, RoadLocation &out) const;
    float gradeAt(const Map &map, float x, float z,
                  float directionX, float directionZ) const;
    void render(const Map &map, Draw *draw, Game *game,
                const Camera &camera, bool drawShadow) const;
    void renderSegment(const Map &map, int axis, int line, int segment,
                       Draw *draw, Game *game, const Camera &camera,
                       bool drawShadow) const;
    void renderSegmentPart(const Map &map, int axis, int line, int segment,
                           int part, Draw *draw, Game *game,
                           const Camera &camera, bool drawShadow) const;

private:
    Sprite3D *templates[2] = {nullptr, nullptr};
    Sprite3D *hillParts[HILL_PARTS] = {};
    Level *level = nullptr;
};
