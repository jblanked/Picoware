#include "entity.hpp"
#include "game.hpp"
#include "level.hpp"
#include "sprite3d.hpp"
#include "../engine_config.hpp"
#include ENGINE_LCD_INCLUDE
#include <math.h>

#ifdef ENGINE_LOG_INCLUDE
#include ENGINE_LOG_INCLUDE
#endif

const float Level::uvSampleWeights[13][3] = {
    {0.75f, 0.25f, 0.0f},
    {0.5f, 0.5f, 0.0f},
    {0.25f, 0.75f, 0.0f},
    {0.0f, 0.75f, 0.25f},
    {0.0f, 0.5f, 0.5f},
    {0.0f, 0.25f, 0.75f},
    {0.25f, 0.0f, 0.75f},
    {0.5f, 0.0f, 0.5f},
    {0.75f, 0.0f, 0.25f},
    {2.0f / 3.0f, 1.0f / 6.0f, 1.0f / 6.0f},
    {1.0f / 6.0f, 2.0f / 3.0f, 1.0f / 6.0f},
    {1.0f / 6.0f, 1.0f / 6.0f, 2.0f / 3.0f},
    {1.0f / 3.0f, 1.0f / 3.0f, 1.0f / 3.0f}};

// Default Constructor
Level::Level()
    : name(""),
      size(Vector(0, 0)),
      clearAllowed(true),
      gameRef(nullptr),
      entity_count(0),
      entities(nullptr),
      lightDirection(Vector(0.577f, 0.577f, 0.577f)),
      renderOrder(nullptr),
      spriteTriangleOrder(nullptr),
      spriteWorldTriangles(nullptr),
      spriteTriangleDepths(nullptr),
      spriteTriangleCapacity(0),
      textureCacheBuffer{},
      textureCacheAddress{},
      textureCacheWidth{},
      textureCacheHeight{},
      textureCacheRecency{},
      textureCacheCounter(0),
      shadowColor(0),
      cam_last(Vector(0, 0)),
      cam_last_valid(false),
      _start{},
      _stop{}
{
}

// Parameterized Constructor
Level::Level(const char *name, const Vector &size, Game *game, CallbackLevel start, CallbackLevel stop)
    : name(name),
      size(size),
      clearAllowed(true),
      gameRef(game),
      entity_count(0),
      entities(nullptr),
      lightDirection(Vector(0.577f, 0.577f, 0.577f)),
      renderOrder(nullptr),
      spriteTriangleOrder(nullptr),
      spriteWorldTriangles(nullptr),
      spriteTriangleDepths(nullptr),
      spriteTriangleCapacity(0),
      textureCacheBuffer{},
      textureCacheAddress{},
      textureCacheWidth{},
      textureCacheHeight{},
      textureCacheRecency{},
      textureCacheCounter(0),
      shadowColor(0),
      cam_last(Vector(0, 0)),
      cam_last_valid(false),
      _start(start),
      _stop(stop)
{
}

// Destructor
Level::~Level()
{
    clear();
}

// Clear all entities
void Level::clear()
{
    for (int i = 0; i < entity_count; i++)
    {
        if (entities[i] != nullptr)
        {
            entities[i]->stop(this->gameRef);
            // Only delete entities that are not players (players are managed externally)
            if (!entities[i]->is_player)
            {
                ENGINE_MEM_DELETE entities[i];
            }
            entities[i] = nullptr;
        }
    }
    // Free the dynamic array
    ENGINE_MEM_DELETE[] entities;
    entities = nullptr;
    entity_count = 0;
    cam_last_valid = false;
    ENGINE_MEM_FREE(renderOrder);
    renderOrder = nullptr;
    scenery.release();
    ENGINE_MEM_FREE(spriteTriangleOrder);
    spriteTriangleOrder = nullptr;
    ENGINE_MEM_FREE(spriteWorldTriangles);
    spriteWorldTriangles = nullptr;
    ENGINE_MEM_FREE(spriteTriangleDepths);
    spriteTriangleDepths = nullptr;
    spriteTriangleCapacity = 0;
    for (size_t slot = 0; slot < ENGINE_TEXTURE_CACHE_SLOTS; slot++)
    {
        ENGINE_MEM_FREE(textureCacheBuffer[slot]);
        textureCacheBuffer[slot] = nullptr;
        textureCacheAddress[slot] = 0xFFFFFFFFu;
    }
    textureCacheCounter = 0;
}

int Level::clipTexturedPolygon(TexturedVertex *&input, int input_count,
                              TexturedVertex *&output, const Vector &normal, float offset)
{
    float distances[ENGINE_MAX_PROJECTION_VERTICES];
    int inside = 0;
    for (int i = 0; i < input_count; ++i)
    {
        const Vector &v = input[i].position;
        distances[i] = normal.x * v.x + normal.y * v.y + normal.z * v.z + offset;
        if (distances[i] >= 0.0f)
            ++inside;
    }
    if (inside == input_count || inside == 0)
        return inside;

    int output_count = 0;
    int previous_index = input_count - 1;
    for (int i = 0; i < input_count; ++i)
    {
        const TexturedVertex &current = input[i];
        const TexturedVertex &previous = input[previous_index];
        const float current_distance = distances[i];
        const float previous_distance = distances[previous_index];
        if ((current_distance > 0.0f && previous_distance < 0.0f) ||
            (current_distance < 0.0f && previous_distance > 0.0f))
        {
            if (output_count == ENGINE_MAX_PROJECTION_VERTICES)
                return 0;
            const float t = previous_distance / (previous_distance - current_distance);
            TexturedVertex intersection;
            intersection.position = Vector(
                previous.position.x + t * (current.position.x - previous.position.x),
                previous.position.y + t * (current.position.y - previous.position.y),
                previous.position.z + t * (current.position.z - previous.position.z));
            intersection.u = previous.u + t * (current.u - previous.u);
            intersection.v = previous.v + t * (current.v - previous.v);
            output[output_count++] = intersection;
        }
        if (current_distance >= 0.0f)
        {
            if (output_count == ENGINE_MAX_PROJECTION_VERTICES)
                return 0;
            output[output_count++] = current;
        }
        previous_index = i;
    }
    TexturedVertex *old_input = input;
    input = output;
    output = old_input;
    return output_count;
}

// Get list of collisions for a given entity
Entity **Level::collision_list(Entity *entity, int &count) const
{
    count = 0;
    if (entity_count == 0)
    {
        ENGINE_LOG_INFO("Level::collision_list called but no entities are present\n");
        return nullptr;
    }

    Entity **result = ENGINE_MEM_NEW Entity *[entity_count];
    if (!result)
        return nullptr;
    for (int i = 0; i < entity_count; i++)
    {
        if (entities[i] != nullptr &&
            entities[i] != entity && // Skip self
            is_collision(entity, entities[i]))
        {
            result[count++] = entities[i];
        }
    }
    return result;
}

void Level::drawProjectedTexturedTriangle(Draw *draw, const Vector vertices[3], const float uv[6], const Vector &screen,
                                          const uint16_t *texture, uint16_t texture_width, uint16_t texture_height,
                                          uint16_t tint, bool wireframe, unsigned max_depth)
{
    if (!draw || !vertices || !uv || !texture || texture_width == 0 || texture_height == 0 ||
        screen.x < 1 || screen.y < 1)
        return;

    TexturedVertex clipped_a[ENGINE_MAX_PROJECTION_VERTICES];
    TexturedVertex clipped_b[ENGINE_MAX_PROJECTION_VERTICES];
    for (int i = 0; i < 3; ++i)
    {
        clipped_a[i].position = vertices[i];
        clipped_a[i].u = uv[i * 2];
        clipped_a[i].v = uv[i * 2 + 1];
    }

    TexturedVertex *input = clipped_a;
    TexturedVertex *output = clipped_b;
    int clipped_count = 3;
    const float half_width = screen.x * 0.5f;
    const float half_height = screen.y * 0.5f;
    for (int plane = 0; plane < 5; ++plane)
    {
        Vector normal;
        float offset = 0.0f;
        switch (plane)
        {
        case 0:
            normal = Vector(0, 0, 1);
            offset = -0.1f;
            break;
        case 1:
            normal = Vector(screen.y, 0, half_width);
            break;
        case 2:
            normal = Vector(-screen.y, 0, screen.x - 1.0f - half_width);
            break;
        case 3:
            normal = Vector(0, -screen.y, half_height);
            break;
        default:
            normal = Vector(0, screen.y, screen.y - 1.0f - half_height);
            break;
        }

        clipped_count = clipTexturedPolygon(input, clipped_count, output, normal, offset);
        if (clipped_count < 3)
            return;
    }

    for (int fan = 1; fan + 1 < clipped_count; ++fan)
    {
        const int indices[3] = {0, fan, fan + 1};
        Vector triangle_vertices[3];
        float projected_uv[6];
        for (int i = 0; i < 3; ++i)
        {
            const int index = indices[i];
            const TexturedVertex &vertex = input[index];
            triangle_vertices[i] = vertex.position;
            projected_uv[i * 2] = vertex.u;
            projected_uv[i * 2 + 1] = vertex.v;
        }
        drawSubdividedTexturedTriangle(
            draw, triangle_vertices, projected_uv, screen, texture,
            texture_width, texture_height, tint, 0, max_depth);
        if (wireframe)
        {
            Vector projected[3];
            for (int i = 0; i < 3; ++i)
                projected[i] = projectTexturedVertex(triangle_vertices[i], screen);
            for (int i = 0; i < 3; ++i)
            {
                const Vector &a = projected[i];
                const Vector &b = projected[(i + 1) % 3];
                draw->line(static_cast<uint16_t>(a.x), static_cast<uint16_t>(a.y),
                           static_cast<uint16_t>(b.x), static_cast<uint16_t>(b.y));
            }
        }
    }
}

void Level::drawProjectedTriangle(Draw *draw, const Vector vertices[3], const Vector &screen, uint16_t color, bool wireframe, bool clamp, uint8_t alpha)
{
    Vector polygon[ENGINE_MAX_PROJECTION_VERTICES];
    const int count = projectionProject(vertices, screen.x, screen.y, clamp, polygon);
    if (count < 3)
        return;
    uint16_t x[ENGINE_MAX_PROJECTION_VERTICES], y[ENGINE_MAX_PROJECTION_VERTICES];
    for (int i = 0; i < count; ++i)
    {
        x[i] = static_cast<uint16_t>(polygon[i].x);
        y[i] = static_cast<uint16_t>(polygon[i].y);
    }
    if (alpha == 255)
        draw->fillPolygon(x, y, count, color);
    else
        draw->fillPolygonAlpha(x, y, count, color, alpha);
    if (wireframe)
    {
        uint8_t r = (color >> 11) & 0x1F;
        uint8_t g = (color >> 5) & 0x3F;
        uint8_t b = color & 0x1F;
        r += (0x1F - r) >> 1;
        g += (0x3F - g) >> 1;
        b += (0x1F - b) >> 1;
        const uint16_t outline = ((uint16_t)r << 11) | ((uint16_t)g << 5) | b;
        draw->polygon(x, y, count, outline);
    }
}

void Level::drawSubdividedTexturedTriangle(Draw *draw, const Vector vertices[3],
                                           const float uv[6], const Vector &screen,
                                           const uint16_t *texture,
                                           uint16_t texture_width,
                                           uint16_t texture_height, uint16_t tint,
                                           unsigned depth, unsigned max_depth, float max_uv_error)
{
    if (depth < max_depth &&
        needsTextureSubdivision(vertices, uv, texture_width, texture_height, max_uv_error))
    {
        const Vector midpoint01(
            (vertices[0].x + vertices[1].x) * 0.5f,
            (vertices[0].y + vertices[1].y) * 0.5f,
            (vertices[0].z + vertices[1].z) * 0.5f);
        const Vector midpoint12(
            (vertices[1].x + vertices[2].x) * 0.5f,
            (vertices[1].y + vertices[2].y) * 0.5f,
            (vertices[1].z + vertices[2].z) * 0.5f);
        const Vector midpoint20(
            (vertices[2].x + vertices[0].x) * 0.5f,
            (vertices[2].y + vertices[0].y) * 0.5f,
            (vertices[2].z + vertices[0].z) * 0.5f);
        const float uv01[2] = {(uv[0] + uv[2]) * 0.5f,
                               (uv[1] + uv[3]) * 0.5f};
        const float uv12[2] = {(uv[2] + uv[4]) * 0.5f,
                               (uv[3] + uv[5]) * 0.5f};
        const float uv20[2] = {(uv[4] + uv[0]) * 0.5f,
                               (uv[5] + uv[1]) * 0.5f};
        const Vector split_vertices[4][3] = {
            {vertices[0], midpoint01, midpoint20},
            {midpoint01, vertices[1], midpoint12},
            {midpoint20, midpoint12, vertices[2]},
            {midpoint01, midpoint12, midpoint20}};
        const float split_uvs[4][6] = {
            {uv[0], uv[1], uv01[0], uv01[1], uv20[0], uv20[1]},
            {uv01[0], uv01[1], uv[2], uv[3], uv12[0], uv12[1]},
            {uv20[0], uv20[1], uv12[0], uv12[1], uv[4], uv[5]},
            {uv01[0], uv01[1], uv12[0], uv12[1], uv20[0], uv20[1]}};
        for (int i = 0; i < 4; ++i)
            drawSubdividedTexturedTriangle(
                draw, split_vertices[i], split_uvs[i], screen, texture,
                texture_width, texture_height, tint, depth + 1, max_depth, max_uv_error);
        return;
    }

    Vector projected[3] = {
        projectTexturedVertex(vertices[0], screen),
        projectTexturedVertex(vertices[1], screen),
        projectTexturedVertex(vertices[2], screen)};

    draw->fillTexturedTriangle(projected, uv, texture, texture_width,
                               texture_height, tint);
}

// Add an entity to the level
void Level::entity_add(Entity *entity)
{
    if (!entity)
    {
        ENGINE_LOG_INFO("Level::entity_add called with null entity pointer\n");
        return;
    }

    if (!this->gameRef)
    {
        ENGINE_LOG_INFO("Level::entity_add called but level has no reference to game\n");
        return;
    }

    // Allocate a new array with size one greater than the current count
    Entity **newEntities = ENGINE_MEM_NEW Entity * [entity_count + 1];
    if (!newEntities)
    {
        ENGINE_LOG_INFO("Level::entity_add failed to allocate memory for new entity array\n");
        return;
    }

    // Copy the existing entity pointers (if any)
    for (int i = 0; i < entity_count; i++)
    {
        newEntities[i] = entities[i];
    }
    newEntities[entity_count] = entity;

    // Delete the old array
    ENGINE_MEM_DELETE[] entities;
    entities = newEntities;
    entity_count++;
    cam_last_valid = false;

    // Grow the depth-sort scratch buffer to match
    ENGINE_MEM_FREE(renderOrder);
    renderOrder = (int *)ENGINE_MEM_MALLOC(entity_count * sizeof(int));

    // Start the new entity
    entity->start(this->gameRef);
    entity->is_active = true;
}

// Remove an entity from the level
void Level::entity_remove(Entity *entity)
{
    if (!entity)
    {
        ENGINE_LOG_INFO("Level::entity_remove called with null entity pointer\n");
        return;
    }

    if (entity_count == 0)
    {
        ENGINE_LOG_INFO("Level::entity_remove called but no entities are present\n");
        return;
    }

    int remove_index = -1;
    for (int i = 0; i < entity_count; i++)
    {
        if (entities[i] == entity)
        {
            remove_index = i;
            break;
        }
    }

    if (remove_index == -1)
    {
        ENGINE_LOG_INFO("Level::entity_remove called but entity not found\n");
        return;
    }

    // Stop and delete the entity (only if it's not a player - players are managed externally)
    entities[remove_index]->stop(this->gameRef);
    if (!entities[remove_index]->is_player)
    {
        ENGINE_MEM_DELETE entities[remove_index];
    }

    // Allocate a new array with one fewer slot (if any remain)
    Entity **newEntities = (entity_count - 1 > 0) ? ENGINE_MEM_NEW Entity * [entity_count - 1] : nullptr;
    if (!newEntities && entity_count - 1 > 0)
    {
        ENGINE_LOG_INFO("Level::entity_remove failed to allocate memory for new entity array\n");
        return;
    }
    
    // Copy over all pointers except the removed one
    for (int i = 0, j = 0; i < entity_count; i++)
    {
        if (i == remove_index)
            continue;
        newEntities[j++] = entities[i];
    }

    // Free the old array and update state
    ENGINE_MEM_DELETE[] entities;
    entities = newEntities;
    entity_count--;
    cam_last_valid = false;

    // Shrink the depth-sort scratch buffer to match
    ENGINE_MEM_FREE(renderOrder);
    renderOrder = entity_count > 0 ? (int *)ENGINE_MEM_MALLOC(entity_count * sizeof(int)) : nullptr;
}

Entity *Level::getEntity(int index) const
{
    if (index < 0 || index >= entity_count)
    {
        ENGINE_LOG_INFO("Level::getEntity called with out-of-bounds index\n");
        return nullptr;
    }
    return entities[index];
}

// Check if any entity has collided with the given entity
bool Level::has_collided(Entity *entity) const
{
    for (int i = 0; i < entity_count; i++)
    {
        if (entities[i] != nullptr &&
            entities[i] != entity &&
            is_collision(entity, entities[i]))
        {
            return true;
        }
    }
    return false;
}

// Determine if two entities are colliding
bool Level::is_collision(const Entity *a, const Entity *b) const
{
    if (!a || !b)
        return false;

    float ax0 = a->position.x;
    float ax1 = ax0 + a->size.x;
    float az0 = a->position.y;
    float az1 = az0 + (a->size.z > 0.0f ? a->size.z : a->size.y);
    if (a->has3DSprite())
    {
        ax0 = a->aabb_min.x;
        ax1 = a->aabb_max.x;
        az0 = a->aabb_min.z;
        az1 = a->aabb_max.z;
    }

    float bx0 = b->position.x;
    float bx1 = bx0 + b->size.x;
    float bz0 = b->position.y;
    float bz1 = bz0 + (b->size.z > 0.0f ? b->size.z : b->size.y);
    if (b->has3DSprite())
    {
        bx0 = b->aabb_min.x;
        bx1 = b->aabb_max.x;
        bz0 = b->aabb_min.z;
        bz1 = b->aabb_max.z;
    }

    return ax0 < bx1 && ax1 > bx0 && az0 < bz1 && az1 > bz0;
}

void Level::project3DTo2D(const Vector &vertex, const Vector &player_pos, const Vector &player_dir, float view_height, const Vector &screen_size, Vector &result)
{
    // Transform world coordinates to camera coordinates
    const float world_dx = vertex.x - player_pos.x;
    const float world_dz = vertex.z - player_pos.y; // player_pos.y is actually the Z coordinate in world space
    const float world_dy = vertex.y - view_height;  // Height difference from camera

    // Transform to camera space with camera coordinate system
    const float camera_x = world_dx * -player_dir.y + world_dz * player_dir.x;
    const float camera_z = world_dx * player_dir.x + world_dz * player_dir.y;

    // Prevent division by zero and reject points behind camera
    if (camera_z <= 0.1f)
    {
        result.x = -1;
        result.y = -1;
        result.z = 0.0f;
        return; // Invalid point (behind camera)
    }

    // Project to screen coordinates - scale based on screen size
    const float inv_camera_z = 1.0f / camera_z;
    result.x = camera_x * inv_camera_z * screen_size.y + (screen_size.x * 0.5f);
    result.y = -world_dy * inv_camera_z * screen_size.y + (screen_size.y * 0.5f);
    result.z = camera_z; // Store depth
}

float Level::projectionBound(float value, float maximum)
{
    return value < 0 ? 0 : (value > maximum ? maximum : value);
}

int Level::projectionClip(const Vector *input, int count, Vector *output, const Vector &normal, float offset)
{
    int written = 0;
    Vector previous = input[count - 1];
    float previous_distance = projectionDistance(previous, normal, offset);
    for (int i = 0; i < count; ++i)
    {
        const Vector &current = input[i];
        const float current_distance = projectionDistance(current, normal, offset);
        if ((current_distance > 0 && previous_distance < 0) ||
            (current_distance < 0 && previous_distance > 0))
        {
            if (written == ENGINE_MAX_PROJECTION_VERTICES)
                return 0;
            const float t = previous_distance / (previous_distance - current_distance);
            output[written++] = Vector(
                previous.x + t * (current.x - previous.x),
                previous.y + t * (current.y - previous.y),
                previous.z + t * (current.z - previous.z));
        }
        if (current_distance >= 0)
        {
            if (written == ENGINE_MAX_PROJECTION_VERTICES)
                return 0;
            output[written++] = current;
        }
        previous = current;
        previous_distance = current_distance;
    }
    return written;
}

float Level::projectionDistance(const Vector &vertex, const Vector &normal, float offset)
{
    return normal.x * vertex.x + normal.y * vertex.y + normal.z * vertex.z + offset;
}

int Level::projectionProject(const Vector triangle[3], float width, float height, bool clamp, Vector output[ENGINE_MAX_PROJECTION_VERTICES])
{
    if (!isfinite(width) || !isfinite(height) || width < 1 || height < 1)
        return 0;
    for (int i = 0; i < 3; ++i)
    {
        output[i] = triangle[i];
        if (!isfinite(triangle[i].x) || !isfinite(triangle[i].y) || !isfinite(triangle[i].z))
            return 0;
    }

    Vector scratch[ENGINE_MAX_PROJECTION_VERTICES];
    Vector *input = output;
    Vector *target = scratch;
    const float half_width = width * 0.5f;
    const float half_height = height * 0.5f;
    int count = 3;
    for (int plane = 0; plane < (clamp ? 1 : 5); ++plane)
    {
        Vector normal;
        float offset = 0;
        switch (plane)
        {
        case 0:
            normal = Vector(0, 0, 1);
            offset = -0.1f;
            break;
        case 1:
            normal = Vector(height, 0, half_width);
            break;
        case 2:
            normal = Vector(-height, 0, width - 1 - half_width);
            break;
        case 3:
            normal = Vector(0, -height, half_height);
            break;
        default:
            normal = Vector(0, height, height - 1 - half_height);
            break;
        }

        // all inside: clip is a no-op; all outside: clip is empty
        int inside = 0;
        for (int i = 0; i < count; ++i)
            if (projectionDistance(input[i], normal, offset) >= 0)
                ++inside;
        if (inside == count)
            continue;
        if (inside == 0)
            return 0;

        count = projectionClip(input, count, target, normal, offset);
        if (count < 3)
            return 0;
        Vector *previous = input;
        input = target;
        target = previous;
    }

    for (int i = 0; i < count; ++i)
    {
        const Vector &vertex = input[i];
        const float scale = height / (vertex.z < 0.1f ? 0.1f : vertex.z);
        output[i] = Vector(projectionBound(vertex.x * scale + half_width, width - 1),
                           projectionBound(-vertex.y * scale + half_height, height - 1));
    }
    return count;
}

Vector Level::projectTexturedVertex(const Vector &vertex, const Vector &screen)
{
    const float inverse_depth = 1.0f / vertex.z;
    const float scale = screen.y * inverse_depth;
    return Vector(vertex.x * scale + screen.x * 0.5f,
                  -vertex.y * scale + screen.y * 0.5f,
                  inverse_depth);
}

// Render all active entities
void Level::render(Game *game, bool clamp)
{
    // clear the screen and render the entities
    if (clearAllowed)
    {
        game->draw->fillScreen(game->bg_color);
    }

    Camera *gameCamera = game->getCamera();
    Entity *player = nullptr;
    bool hasBillboards = false;
    for (int i = 0; i < entity_count; i++)
    {
        Entity *e = entities[i];
        if (e == nullptr)
            continue;
        if (player == nullptr && e->is_player)
            player = e;
        if (!hasBillboards && e->billboard != nullptr)
            hasBillboards = true;
        if (player != nullptr && hasBillboards)
            break;
    }

    // If using third person perspective, calculate camera from player
    if (gameCamera->perspective == CAMERA_THIRD_PERSON)
    {
        if (player != nullptr)
        {
            // Calculate 3rd person camera position behind the player
            // Normalize direction vector to ensure consistent behavior
            float dir_length = sqrtf(player->direction.x * player->direction.x + player->direction.y * player->direction.y);
            if (dir_length < 0.001f)
            {
                // Fallback if direction is zero
                dir_length = 1.0f;
                player->direction.x = 1; // Default forward direction
                player->direction.y = 0; // Default forward direction
            }
            float normalized_dir_x = player->direction.x / dir_length;
            float normalized_dir_y = player->direction.y / dir_length;

            gameCamera->position.x = player->position.x - normalized_dir_x * gameCamera->distance;
            gameCamera->position.y = player->position.y - normalized_dir_y * gameCamera->distance;
            gameCamera->direction.x = normalized_dir_x;
            gameCamera->direction.y = normalized_dir_y;
            gameCamera->plane.x = player->plane.x;
            gameCamera->plane.y = player->plane.y;
        }
    }

    if (entity_count == 0 && scenery.getCount() == 0)
    {
        return; // Nothing to render
    }

    if (hasBillboards)
        cam_last_valid = false;
    const bool use_depth_order = hasBillboards || gameCamera->perspective == CAMERA_THIRD_PERSON;
    const bool resort = use_depth_order && (hasBillboards || sortOrderChanged(*gameCamera));
    if (resort && renderOrder != nullptr)
    {
        Camera sortCamera = *gameCamera;
        if (gameCamera->perspective == CAMERA_FIRST_PERSON && player)
        {
            sortCamera.position = player->position;
            sortCamera.direction = player->direction;
        }
        for (int i = 0; i < entity_count; i++)
            renderOrder[i] = i;
        // Insertion sort: furthest entities first so closer ones overdraw them
        for (int i = 1; i < entity_count; i++)
        {
            int key_idx = renderOrder[i];
            float key_dist = 0.0f;
            if (entities[key_idx] != nullptr)
            {
                float dx = entities[key_idx]->position.x - gameCamera->position.x;
                float dy = entities[key_idx]->position.y - gameCamera->position.y;
                key_dist = hasBillboards
                               ? (entities[key_idx]->position.x - sortCamera.position.x) * sortCamera.direction.x +
                                     (entities[key_idx]->position.y - sortCamera.position.y) * sortCamera.direction.y
                               : dx * dx + dy * dy;
            }
            int j = i - 1;
            while (j >= 0)
            {
                int cmp_idx = renderOrder[j];
                float cmp_dist = 0.0f;
                if (entities[cmp_idx] != nullptr)
                {
                    float dx = entities[cmp_idx]->position.x - gameCamera->position.x;
                    float dy = entities[cmp_idx]->position.y - gameCamera->position.y;
                    cmp_dist = hasBillboards
                                   ? (entities[cmp_idx]->position.x - sortCamera.position.x) * sortCamera.direction.x +
                                         (entities[cmp_idx]->position.y - sortCamera.position.y) * sortCamera.direction.y
                                   : dx * dx + dy * dy;
                }
                if (cmp_dist < key_dist)
                {
                    renderOrder[j + 1] = renderOrder[j];
                    j--;
                }
                else
                {
                    break;
                }
            }
            renderOrder[j + 1] = key_idx;
        }
    }

    const Vector screenSize = game->draw->getDisplaySize();
    const bool drawShadow = shadowColor != 0 && lightDirection.y > 0.01f;
    Camera entityCamera = *gameCamera;
    if (gameCamera->perspective == CAMERA_FIRST_PERSON && player != nullptr)
    {
        entityCamera.position = player->position;
        entityCamera.direction = player->direction;
    }
    scenery.begin(entityCamera, hasBillboards, use_depth_order, resort);
    for (int i = 0; i < entity_count; i++)
    {
        Entity *ent = entities[use_depth_order && renderOrder ? renderOrder[i] : i];
        if (ent == nullptr || !ent->is_active || !ent->is_visible)
            continue;

        if (ent->has3DSprite())
            ent->update3DSpritePosition();
        if (ent->aabb_dirty)
            ent->updateAABB();

        if (!ent->billboard && ent->type != ENTITY_3D_SPRITE && !isOnScreen(ent, entityCamera, screenSize, game->pos))
            continue;

        scenery.drawBefore(ent->position, game->draw, game);
        ent->render(game->draw, game);
        if (ent->billboard)
        {
            const float facing = atan2f(entityCamera.position.y - ent->position.y, entityCamera.position.x - ent->position.x) - atan2f(ent->direction.y, ent->direction.x);
            Image *img = ent->billboard->viewForFacing(facing, ent->billboard_pose);
            if (img && img->hasData() && img->hasMask())
            {
                int16_t bx, by;
                uint16_t bw, bh;
                if (projectBillboard(entityCamera, ent->position, ent->billboard_world_height, bx, by, bw, bh))
                {
                    img->renderMasked(game->draw, bx, by, bw, bh);
                }
            }
            continue;
        }
        if (ent->sprite != nullptr)
            ent->sprite->render(game->draw, ent->position.x - game->pos.x,
                                ent->position.y - game->pos.y);
        if (!ent->has3DSprite())
            continue;

        if (gameCamera->perspective == CAMERA_FIRST_PERSON)
        {
            if (ent->is_player)
                render3DSprite(ent->sprite_3d, game->draw, ent->position, ent->direction,
                               gameCamera->height, clamp, drawShadow);
            else if (player != nullptr)
                render3DSprite(ent->sprite_3d, game->draw, player->position, player->direction,
                               gameCamera->height, clamp, drawShadow);
        }
        else if (gameCamera->perspective == CAMERA_THIRD_PERSON)
        {
            render3DSprite(ent->sprite_3d, game->draw, gameCamera->position, gameCamera->direction,
                           gameCamera->height, clamp, drawShadow);
        }
    }
    scenery.finish(game->draw, game);

    if (clearAllowed)
    {
        // send newly drawn pixels to the display
        game->draw->swap();
    }
}

bool Level::sortOrderChanged(const Camera &camera)
{
    bool changed = !cam_last_valid;
    for (int i = 0; i < entity_count; ++i)
    {
        if (entities[i] != nullptr && entities[i]->moved)
        {
            entities[i]->moved = false;
            changed = true;
        }
    }
    const float dx = camera.position.x - cam_last.x;
    const float dy = camera.position.y - cam_last.y;
    if (dx * dx + dy * dy > 1e-6f)
        changed = true;
    cam_last = camera.position;
    cam_last_valid = true;
    return changed;
}

bool Level::isOnScreen(const Entity *entity, const Camera &camera, const Vector &screen,
                       const Vector &game_position) const
{
    if (entity == nullptr)
        return false;
    if (screen.x < 1 || screen.y < 1)
        return false;

    const Vector &minimum = entity->aabb_min;
    const Vector &maximum = entity->aabb_max;
    if (!entity->has3DSprite())
    {
        const float sx0 = minimum.x - game_position.x;
        const float sx1 = maximum.x - game_position.x;
        const float sy0 = minimum.y - game_position.y;
        const float sy1 = maximum.y - game_position.y;
        return !(sx1 < 0 || sy1 < 0 || sx0 >= screen.x || sy0 >= screen.y);
    }

    const float half_width = screen.x * 0.5f;
    const float half_height = screen.y * 0.5f;
    const bool drawShadow = shadowColor != 0 && lightDirection.y > 0.01f;
    const float slx = drawShadow ? lightDirection.x / lightDirection.y : 0.0f;
    const float slz = drawShadow ? lightDirection.z / lightDirection.y : 0.0f;
    float sx0 = screen.x;
    float sx1 = -1;
    float sy0 = screen.y;
    float sy1 = -1;
    bool has_front_corner = false;
    bool crosses_near_plane = false;
    const int corner_count = drawShadow ? 16 : 8;
    for (int i = 0; i < corner_count; ++i)
    {
        const float world_x = i & 1 ? maximum.x : minimum.x;
        const float world_y = i & 2 ? maximum.y : minimum.y;
        const float world_z = i & 4 ? maximum.z : minimum.z;
        const bool shadow = i >= 8;
        const float x = shadow ? world_x - world_y * slx : world_x;
        const float y = shadow ? 0.0f : world_y;
        const float z = shadow ? world_z - world_y * slz : world_z;
        const float dx = x - camera.position.x;
        const float dz = z - camera.position.y;
        const float camera_x = dx * -camera.direction.y + dz * camera.direction.x;
        const float camera_y = y - camera.height;
        const float camera_z = dx * camera.direction.x + dz * camera.direction.y;
        if (camera_z <= 0.1f)
        {
            crosses_near_plane = true;
            continue;
        }

        has_front_corner = true;
        const float scale = screen.y / camera_z;
        const float sx = camera_x * scale + half_width;
        const float sy = -camera_y * scale + half_height;
        if (sx < sx0)
            sx0 = sx;
        if (sx > sx1)
            sx1 = sx;
        if (sy < sy0)
            sy0 = sy;
        if (sy > sy1)
            sy1 = sy;
    }
    if (!has_front_corner)
        return false;
    if (crosses_near_plane)
        return true;
    return !(sx1 < 0 || sy1 < 0 || sx0 >= screen.x || sy0 >= screen.y);
}

void Level::render3DSprite(const Sprite3D *sprite3d, Draw *draw, const Vector &player_pos, const Vector &player_dir, float view_height, bool clamp, bool drawShadow, unsigned textureSubdivisionDepth)
{
    if (!sprite3d)
        return;

    const Vector screenSize = draw->getDisplaySize();
    const float camA = -player_dir.y;
    const float camB = player_dir.x;
    const float camC = player_dir.x;
    const float camD = player_dir.y;
    const bool doShadow = drawShadow && shadowColor != 0 && lightDirection.y > 0.01f;
    const float slx = doShadow ? lightDirection.x / lightDirection.y : 0.0f;
    const float slz = doShadow ? lightDirection.z / lightDirection.y : 0.0f;

    const uint16_t triangle_count = sprite3d->getTriangleCount();
    const uint16_t *texture = nullptr;
    uint16_t texture_width = 0;
    uint16_t texture_height = 0;
    const bool has_texture = sprite3d->getTexture(texture, texture_width, texture_height);
#ifdef ENGINE_LCD_TEXTURED_TRIANGLE
    if (has_texture && !texture)
    {
        // cached copy per texture address
        const uint32_t texture_address = sprite3d->getTexturePsramAddress();
        uint16_t cache_slot = 0;
        bool cache_hit = false;
        for (uint16_t slot = 0; slot < ENGINE_TEXTURE_CACHE_SLOTS; ++slot)
        {
            if (textureCacheAddress[slot] == texture_address &&
                textureCacheWidth[slot] == texture_width &&
                textureCacheHeight[slot] == texture_height)
            {
                cache_slot = slot;
                cache_hit = true;
                break;
            }
        }
        if (cache_hit)
        {
            texture = textureCacheBuffer[cache_slot];
            textureCacheRecency[cache_slot] = ++textureCacheCounter;
        }
        else
        {
            for (uint16_t slot = 1; slot < ENGINE_TEXTURE_CACHE_SLOTS; ++slot)
                if (textureCacheRecency[slot] < textureCacheRecency[cache_slot])
                    cache_slot = slot;
            ENGINE_MEM_FREE(textureCacheBuffer[cache_slot]);
            textureCacheBuffer[cache_slot] = nullptr;
            textureCacheAddress[cache_slot] = 0xFFFFFFFFu;
            const size_t pixel_count = static_cast<size_t>(texture_width) * texture_height;
            if (pixel_count <= static_cast<size_t>(-1) / sizeof(uint16_t))
            {
                const size_t texture_size = pixel_count * sizeof(uint16_t);
                uint16_t *buffer = static_cast<uint16_t *>(ENGINE_MEM_MALLOC(texture_size));
                if (buffer && sprite3d->getTexture(buffer, texture_size))
                {
                    textureCacheBuffer[cache_slot] = buffer;
                    textureCacheAddress[cache_slot] = texture_address;
                    textureCacheWidth[cache_slot] = texture_width;
                    textureCacheHeight[cache_slot] = texture_height;
                    textureCacheRecency[cache_slot] = ++textureCacheCounter;
                    texture = buffer;
                }
                else
                    ENGINE_MEM_FREE(buffer);
            }
        }
    }
#endif
    bool sort_triangles = sprite3d->isDepthSortEnabled() && triangle_count > 1;
    if (sort_triangles && triangle_count > spriteTriangleCapacity)
    {
        uint16_t *new_order = (uint16_t *)ENGINE_MEM_MALLOC(
            triangle_count * sizeof(uint16_t));
        float *new_depths = (float *)ENGINE_MEM_MALLOC(
            triangle_count * sizeof(float));
        Triangle3D *new_world = (Triangle3D *)ENGINE_MEM_MALLOC(
            triangle_count * sizeof(Triangle3D));
        if (new_order && new_depths && new_world)
        {
            ENGINE_MEM_FREE(spriteTriangleOrder);
            ENGINE_MEM_FREE(spriteTriangleDepths);
            ENGINE_MEM_FREE(spriteWorldTriangles);
            spriteTriangleOrder = new_order;
            spriteTriangleDepths = new_depths;
            spriteWorldTriangles = new_world;
            spriteTriangleCapacity = triangle_count;
        }
        else
        {
            ENGINE_MEM_FREE(new_order);
            ENGINE_MEM_FREE(new_depths);
            ENGINE_MEM_FREE(new_world);
            sort_triangles = false;
        }
    }
    if (!spriteTriangleOrder || !spriteTriangleDepths || !spriteWorldTriangles)
        sort_triangles = false;

    uint16_t render_count = triangle_count;
    if (sort_triangles)
    {
        if (!sprite3d->getWorldTriangles(0, spriteWorldTriangles, triangle_count))
            return;

        uint16_t sorted_count = 0;
        for (uint16_t triangle_index = 0; triangle_index < triangle_count; ++triangle_index)
        {
            const Triangle3D &triangle = spriteWorldTriangles[triangle_index];

            // Back-face cull: skip triangles facing away
            const float cx = (triangle.x1 + triangle.x2 + triangle.x3) * (1.0f / 3.0f);
            const float cy = (triangle.y1 + triangle.y2 + triangle.y3) * (1.0f / 3.0f);
            const float cz = (triangle.z1 + triangle.z2 + triangle.z3) * (1.0f / 3.0f);
            const float e1x = triangle.x2 - triangle.x1;
            const float e1y = triangle.y2 - triangle.y1;
            const float e1z = triangle.z2 - triangle.z1;
            const float e2x = triangle.x3 - triangle.x1;
            const float e2y = triangle.y3 - triangle.y1;
            const float e2z = triangle.z3 - triangle.z1;
            const float nx = e1y * e2z - e1z * e2y;
            const float ny = e1z * e2x - e1x * e2z;
            const float nz = e1x * e2y - e1y * e2x;
            if (nx * (player_pos.x - cx) + ny * (view_height - cy) +
                    nz * (player_pos.y - cz) <=
                0.0f)
                continue;

            const float delta_x = cx - player_pos.x;
            const float delta_z = cz - player_pos.y;
            spriteTriangleDepths[triangle_index] = delta_x * player_dir.x + delta_z * player_dir.y;
            spriteTriangleOrder[sorted_count] = triangle_index;
            ++sorted_count;
        }

        for (uint16_t gap = sorted_count / 2; gap > 0; gap /= 2)
        {
            for (uint16_t current = gap; current < sorted_count; ++current)
            {
                const uint16_t triangle_index = spriteTriangleOrder[current];
                const float depth = spriteTriangleDepths[triangle_index];
                uint16_t insert = current;
                while (insert >= gap)
                {
                    const uint16_t prior = spriteTriangleOrder[insert - gap];
                    const float prior_depth = spriteTriangleDepths[prior];
                    if (!(prior_depth < depth || (prior_depth == depth && prior > triangle_index)))
                        break;
                    spriteTriangleOrder[insert] = prior;
                    insert -= gap;
                }
                spriteTriangleOrder[insert] = triangle_index;
            }
        }
        render_count = sorted_count;
    }

    for (uint16_t draw_index = 0; draw_index < render_count; ++draw_index)
    {
        const uint16_t triangle_index = sort_triangles
                                            ? spriteTriangleOrder[draw_index]
                                            : draw_index;
        Triangle3D triangle;
        if (sort_triangles)
            triangle = spriteWorldTriangles[triangle_index];
        else if (!sprite3d->getTransformedTriangle(triangle_index, player_pos, triangle, view_height))
            continue;

        const float xs[] = {triangle.x1, triangle.x2, triangle.x3};
        const float ys[] = {triangle.y1, triangle.y2, triangle.y3};
        const float zs[] = {triangle.z1, triangle.z2, triangle.z3};
        Vector vertices[3];
        if (doShadow)
        {
            for (int j = 0; j < 3; ++j)
            {
                const float sx = xs[j] - player_pos.x - ys[j] * slx;
                const float sz = zs[j] - player_pos.y - ys[j] * slz;
                vertices[j] = Vector(sx * camA + sz * camB, -view_height, sx * camC + sz * camD);
            }
            drawProjectedTriangle(draw, vertices, screenSize, shadowColor, false, clamp, 128);
        }
        for (int j = 0; j < 3; ++j)
        {
            const float wx = xs[j] - player_pos.x;
            const float wz = zs[j] - player_pos.y;
            vertices[j] = Vector(wx * camA + wz * camB, ys[j] - view_height, wx * camC + wz * camD);
        }
        float uv[6];
        if (has_texture && sprite3d->getTriangleUVs(triangle_index, uv))
        {
            drawProjectedTexturedTriangle(draw, vertices, uv, screenSize, texture,
                                          texture_width, texture_height, triangle.color,
                                          triangle.wireframe, textureSubdivisionDepth);
        }
        else
        {
            drawProjectedTriangle(draw, vertices, screenSize, triangle.color, triangle.wireframe, clamp);
        }
    }
}

void Level::render3DSprite(const char *path, Draw *draw, const Vector &player_pos, const Vector &player_dir, float view_height, bool clamp, bool wireframe, bool drawShadow)
{
    if (!path)
        return;

    Sprite3D *sprite3d = ENGINE_MEM_NEW Sprite3D();
    if (!sprite3d)
    {
        ENGINE_LOG_INFO("Level::render3DSprite failed to allocate memory for Sprite3D\n");
        return;
    }
    if (!sprite3d->fromPath(path, wireframe))
    {
        ENGINE_LOG_INFO("Level::render3DSprite failed to load Sprite3D from path: %s\n", path);
        ENGINE_MEM_DELETE sprite3d;
        sprite3d = nullptr;
        return;
    }

    render3DSprite(sprite3d, draw, player_pos, player_dir, view_height, clamp, drawShadow);

    ENGINE_MEM_DELETE sprite3d;
    sprite3d = nullptr;
}

void Level::setLightDirection(float x, float y, float z)
{
    float len = sqrtf(x * x + y * y + z * z);
    if (len > 0.0001f)
    {
        lightDirection.x = x / len;
        lightDirection.y = y / len;
        lightDirection.z = z / len;
    }
}

// Start the level
void Level::start()
{
    if (_start)
    {
        _start(*this);
    }
}

// Stop the level
void Level::stop()
{
    if (_stop)
    {
        _stop(*this);
    }
}

bool Level::needsTextureSubdivision(const Vector vertices[3], const float uv[6],
                                    uint16_t texture_width, uint16_t texture_height, float max_uv_error)
{
    const float reciprocal_depth[3] = {
        1.0f / vertices[0].z, 1.0f / vertices[1].z, 1.0f / vertices[2].z};
    for (int sample = 0; sample < 13; ++sample)
    {
        float inverse_depth = 0.0f;
        float affine_u = 0.0f;
        float affine_v = 0.0f;
        float perspective_u = 0.0f;
        float perspective_v = 0.0f;
        for (int i = 0; i < 3; ++i)
        {
            const float weight = uvSampleWeights[sample][i];
            const float reciprocal_z = reciprocal_depth[i];
            inverse_depth += weight * reciprocal_z;
            affine_u += weight * uv[i * 2];
            affine_v += weight * uv[i * 2 + 1];
            perspective_u += weight * uv[i * 2] * reciprocal_z;
            perspective_v += weight * uv[i * 2 + 1] * reciprocal_z;
        }

        const float error_u =
            fabsf(affine_u - perspective_u / inverse_depth) * texture_width;
        const float error_v =
            fabsf(affine_v - perspective_v / inverse_depth) * texture_height;
        if (error_u > max_uv_error || error_v > max_uv_error)
            return true;
    }
    return false;
}

// Update all active entities
void Level::update(Game *game)
{
    if (!game)
        return;

    for (int i = entity_count - 1; i >= 0; i--)
    {
        Entity *ent = getEntity(i);
        if (!ent)
            continue;

        if (!ent->is_active)
        {
            entity_remove(ent);
            continue;
        }

        ent->update(game);

        if (!game)
            break;

        for (int j = entity_count - 1; j > i; j--)
        {
            Entity *other = getEntity(j);
            if (!other || !other->is_active || !is_collision(ent, other))
                continue;

            ent->collision(other, game);
            if (!ent->is_active)
                break;

            other->collision(ent, game);
        }
    }
}

bool Level::projectBillboard(const Camera &cam, const Vector &epos, float world_height,
                             int16_t &out_x, int16_t &out_y, uint16_t &out_w, uint16_t &out_h)
{
    const float camA = -cam.direction.y, camB = cam.direction.x;
    const float wx = epos.x - cam.position.x, wz = epos.y - cam.position.y;
    const float camera_x = wx * camA + wz * camB;
    const float camera_z = wx * cam.direction.x + wz * cam.direction.y;
    if (!(camera_z > 0.1f && camera_z <= 60.0f))
        return false;

    const Vector screenSize = gameRef->draw->getDisplaySize();
    const float scale = screenSize.y / camera_z;
    const float sx = camera_x * scale + screenSize.x * 0.5f;
    const float feet = cam.height * scale + screenSize.y * 0.5f;
    const float top = -(world_height - cam.height) * scale + screenSize.y * 0.5f;
    const float h = feet - top;
    float w = world_height * scale;
    if (!(w >= 1.0f && h >= 1.0f && h <= 65535.0f))
        return false;
    if (w > screenSize.x)
        w = screenSize.x;

    const float left = sx - w * 0.5f;
    if (!(left > -w && left < screenSize.x && top > -h && top < screenSize.y &&
          left >= -32768.0f && left <= 32767.0f && top >= -32768.0f && top <= 32767.0f))
        return false;
    out_x = static_cast<int16_t>(left + (left < 0 ? -0.5f : 0.5f));
    out_y = static_cast<int16_t>(top + (top < 0 ? -0.5f : 0.5f));
    out_w = static_cast<uint16_t>(w + 0.5f);
    out_h = static_cast<uint16_t>(h + 0.5f);
    return true;
}
