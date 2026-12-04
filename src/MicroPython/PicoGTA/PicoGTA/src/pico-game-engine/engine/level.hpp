#pragma once
#include "vector.hpp"
#include "camera.hpp"
#include "callback.hpp"
#include "scenery.hpp"

#ifndef ENGINE_MAX_PROJECTION_VERTICES
#define ENGINE_MAX_PROJECTION_VERTICES 8
#endif

#ifndef ENGINE_TEXTURE_CACHE_SLOTS
#define ENGINE_TEXTURE_CACHE_SLOTS 3
#endif

#ifndef ENGINE_MAX_TEXTURE_SUBDIVISION_DEPTH
#define ENGINE_MAX_TEXTURE_SUBDIVISION_DEPTH 6
#endif

#ifndef ENGINE_MAX_TEXTURE_UV_ERROR_TEXELS
#define ENGINE_MAX_TEXTURE_UV_ERROR_TEXELS 0.5f
#endif

// Forward declarations
class Game;
class Sprite3D;
class Entity;
class Triangle3D;

class Level
{
public:
    Level(); // Default constructor
    Level(const char *name,
          const Vector &size,
          Game *game,
          CallbackLevel start = {},
          CallbackLevel stop = {});
    virtual ~Level();

    // Member Functions
    void clear();
    Entity **collision_list(Entity *entity, int &count) const;
    void entity_add(Entity *entity);
    void entity_remove(Entity *entity);
    Entity *getEntity(int index) const;
    int getEntityCount() const { return entity_count; }
    const Vector &getLightDirection() const { return lightDirection; }
    uint16_t getShadowColor() const { return shadowColor; }
    bool has_collided(Entity *entity) const;
    bool isClearAllowed() const noexcept { return clearAllowed; }
    bool is_collision(const Entity *a, const Entity *b) const;
    void project3DTo2D(const Vector &vertex, const Vector &player_pos, const Vector &player_dir, float view_height, const Vector &screen_size, Vector &result);
    virtual void render(Game *game, bool clamp = false);
    void render3DSprite(const Sprite3D *sprite3d, Draw *draw, const Vector &player_pos, const Vector &player_dir, float view_height, bool clamp = false, bool drawShadow = false, unsigned textureSubdivisionDepth = ENGINE_MAX_TEXTURE_SUBDIVISION_DEPTH);
    void render3DSprite(const char *path, Draw *draw, const Vector &player_pos, const Vector &player_dir, float view_height, bool clamp = false, bool wireframe = true, bool drawShadow = false);
    void setClearAllowed(bool status) { clearAllowed = status; }
    void setLightDirection(float x, float y, float z);
    void setGame(Game *game) { gameRef = game; }
    void setShadowColor(uint16_t color) { shadowColor = color; }
    virtual void start();
    virtual void stop();
    virtual void update(Game *game);

    const char *name;
    Vector size;
    Scenery scenery;

private:
    struct TexturedVertex
    {
        Vector position;
        float u;
        float v;
    };
    bool projectBillboard(const Camera &cam, const Vector &epos, float world_height,
                          int16_t &out_x, int16_t &out_y, uint16_t &out_w, uint16_t &out_h);
    int clipTexturedPolygon(const TexturedVertex *input, int input_count,
                            TexturedVertex *output, const Vector &normal, float offset);
    void drawProjectedTriangle(Draw *draw, const Vector vertices[3], const Vector &screen, uint16_t color, bool wireframe, bool clamp, uint8_t alpha = 255);
    void drawProjectedTexturedTriangle(Draw *draw, const Vector vertices[3], const float uv[6], const Vector &screen,
                                       const uint16_t *texture, uint16_t texture_width, uint16_t texture_height,
                                       uint16_t tint, bool wireframe, unsigned max_depth);
    void drawSubdividedTexturedTriangle(Draw *draw, const Vector vertices[3],
                                        const float uv[6], const Vector &screen,
                                        const uint16_t *texture,
                                        uint16_t texture_width,
                                        uint16_t texture_height, uint16_t tint,
                                        unsigned depth, unsigned max_depth = ENGINE_MAX_TEXTURE_SUBDIVISION_DEPTH,
                                        float max_uv_error = ENGINE_MAX_TEXTURE_UV_ERROR_TEXELS);
    float projectionBound(float value, float maximum);
    int projectionClip(const Vector *input, int count, Vector *output, const Vector &normal, float offset);
    float projectionDistance(const Vector &vertex, const Vector &normal, float offset);
    int projectionProject(const Vector triangle[3], float width, float height, bool clamp, Vector output[ENGINE_MAX_PROJECTION_VERTICES]);
    Vector projectTexturedVertex(const Vector &vertex, const Vector &screen);
    bool sortOrderChanged(const Camera &camera);
    float texturedTriangleUvError(const Vector vertices[3], const float uv[6],
                                  uint16_t texture_width, uint16_t texture_height);
    bool isOnScreen(const Entity *entity, const Camera &camera, const Vector &screen, const Vector &game_position) const;
    bool clearAllowed;
    Game *gameRef;
    int entity_count;
    Entity **entities;
    Vector lightDirection;
    int *renderOrder;
    uint16_t *spriteTriangleOrder;
    Triangle3D *spriteWorldTriangles;
    float *spriteTriangleDepths;
    uint16_t spriteTriangleCapacity;
    uint16_t *textureCacheBuffer[ENGINE_TEXTURE_CACHE_SLOTS];
    uint32_t textureCacheAddress[ENGINE_TEXTURE_CACHE_SLOTS];
    uint16_t textureCacheWidth[ENGINE_TEXTURE_CACHE_SLOTS];
    uint16_t textureCacheHeight[ENGINE_TEXTURE_CACHE_SLOTS];
    uint32_t textureCacheRecency[ENGINE_TEXTURE_CACHE_SLOTS];
    uint32_t textureCacheCounter;
    uint16_t shadowColor;
    Vector cam_last;
    bool cam_last_valid;
    // Callback Functions
    CallbackLevel _start;
    CallbackLevel _stop;
    const float uvSampleWeights[13][3] = {
        {0.75f, 0.25f, 0.0f}, {0.5f, 0.5f, 0.0f}, {0.25f, 0.75f, 0.0f}, {0.0f, 0.75f, 0.25f}, {0.0f, 0.5f, 0.5f}, {0.0f, 0.25f, 0.75f}, {0.25f, 0.0f, 0.75f}, {0.5f, 0.0f, 0.5f}, {0.75f, 0.0f, 0.25f}, {2.0f / 3.0f, 1.0f / 6.0f, 1.0f / 6.0f}, {1.0f / 6.0f, 2.0f / 3.0f, 1.0f / 6.0f}, {1.0f / 6.0f, 1.0f / 6.0f, 2.0f / 3.0f}, {1.0f / 3.0f, 1.0f / 3.0f, 1.0f / 3.0f}};
};
