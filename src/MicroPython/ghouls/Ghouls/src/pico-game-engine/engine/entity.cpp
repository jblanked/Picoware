#include "entity.hpp"
#include "game.hpp"
#include "sprite3d.hpp"
#include "image.hpp"

#ifdef ENGINE_LOG_INCLUDE
#include ENGINE_LOG_INCLUDE
#endif

Entity::Entity(
    const char *name,
    EntityType type,
    Vector position,
    Vector size,
    Image *sprite_data,
    Image *sprite_left_data,
    Image *sprite_right_data,
    CallbackEntityGame start,
    CallbackEntityGame stop,
    CallbackEntityGame update,
    CallbackEntityDrawGame render,
    CallbackEntityEntityGame collision,
    bool is_8bit_sprite,
    Sprite3DType sprite_3d_type,
    uint16_t sprite_3d_color)
{
    this->name = name;
    this->type = type;
    this->position = position;
    this->old_position = position;
    this->moved = false;
    this->aabb_min = position;
    this->aabb_max = position;
    this->aabb_dirty = true;
    this->direction = Vector(1, 0, 0, true);
    this->plane = Vector(0, 0);
    this->size = size;
    this->sprite = sprite_data;
    this->sprite_left = sprite_left_data;
    this->sprite_right = sprite_right_data;
    this->_start = start;
    this->_stop = stop;
    this->_update = update;
    this->_render = render;
    this->_collision = collision;
    this->is_active = false;
    this->is_visible = true;
    this->is_player = false;
    this->is_8bit = is_8bit_sprite;

    // initialize additional properties
    this->state = ENTITY_IDLE;
    this->start_position = position;
    this->end_position = position;
    this->move_timer = 0;
    this->elapsed_move_timer = 0;
    this->radius = this->size.x / 2;
    this->speed = 0;
    this->attack_timer = 0;
    this->elapsed_attack_timer = 0;
    this->strength = 0;
    this->health = 0;
    this->max_health = 0;
    this->level = 0;
    this->xp = 0;
    this->health_regen = 0;
    this->elapsed_health_regen = 0;

    // Initialize 3D sprite properties
    this->sprite_3d = nullptr;
    this->sprite_3d_type = sprite_3d_type;
    this->sprite_rotation = 0.0f;
    this->sprite_scale = 1.0f;

    // Create 3D sprite if type is specified
    if (sprite_3d_type != SPRITE_3D_NONE)
    {
        create3DSprite(sprite_3d_type, size.y, size.x, 0.0f, sprite_3d_color);
    }
    updateAABB();
}

Entity::~Entity()
{
    // Clean up 3D sprite first
    destroy3DSprite();

    if (this->sprite != NULL)
    {
        ENGINE_MEM_DELETE this->sprite;
        this->sprite = NULL;
    }
    if (this->sprite_left != NULL)
    {
        ENGINE_MEM_DELETE this->sprite_left;
        this->sprite_left = NULL;
    }
    if (this->sprite_right != NULL)
    {
        ENGINE_MEM_DELETE this->sprite_right;
        this->sprite_right = NULL;
    }
}

void Entity::collision(Entity *other, Game *game)
{
    if (this->_collision)
    {
        this->_collision(this, other, game);
    }
}

void Entity::create3DSprite(Sprite3DType type, float height, float width, float rotation, uint16_t color)
{
    // Clean up any existing sprite first
    destroy3DSprite();

    sprite_3d_type = type;
    sprite_rotation = rotation;

    switch (type)
    {
    case SPRITE_3D_HUMANOID:
        sprite_3d = ENGINE_MEM_NEW Sprite3D();
        if (sprite_3d)
            sprite_3d->initializeAsHumanoid(position, height, rotation, color);
        else
            sprite_3d_type = SPRITE_3D_NONE;
        break;

    case SPRITE_3D_TREE:
        sprite_3d = ENGINE_MEM_NEW Sprite3D();
        if (sprite_3d)
            sprite_3d->initializeAsTree(position, height, color);
        else
            sprite_3d_type = SPRITE_3D_NONE;
        break;

    case SPRITE_3D_HOUSE:
        sprite_3d = ENGINE_MEM_NEW Sprite3D();
        if (sprite_3d)
            sprite_3d->initializeAsHouse(position, width, height, rotation, color);
        else
            sprite_3d_type = SPRITE_3D_NONE;
        break;

    case SPRITE_3D_PILLAR:
        sprite_3d = ENGINE_MEM_NEW Sprite3D();
        if (sprite_3d)
            sprite_3d->initializeAsPillar(position, height, width, color);
        else
            sprite_3d_type = SPRITE_3D_NONE;
        break;

    case SPRITE_3D_CUSTOM:
    case SPRITE_3D_NONE:
    default:
        sprite_3d = nullptr;
        break;
    }
}

void Entity::destroy3DSprite()
{
    if (sprite_3d != nullptr)
    {
        ENGINE_MEM_DELETE sprite_3d;
        sprite_3d = nullptr;
    }
    sprite_3d_type = SPRITE_3D_NONE;
    aabb_dirty = true;
}

bool Entity::has3DSprite() const
{
    return sprite_3d != nullptr && sprite_3d_type != SPRITE_3D_NONE;
}

bool Entity::hasChangedPosition() const
{
    return (this->position.x != this->old_position.x) || (this->position.y != this->old_position.y);
}

Vector Entity::position_get()
{
    return this->position;
}

void Entity::position_set(Vector value)
{
    if (position != value)
    {
        moved = true;
        aabb_dirty = true;
    }
    this->old_position.x = this->position.x;
    this->old_position.y = this->position.y;
    this->old_position.z = this->position.z;
    this->old_position.integer = this->position.integer;
    this->position.x = value.x;
    this->position.y = value.y;
    this->position.z = value.z;
    this->position.integer = value.integer;

    // Automatically update 3D sprite position if it exists
    if (sprite_3d != nullptr)
    {
        sprite_3d->setPosition(position);
    }
}

void Entity::position_set(float x, float y, float z, bool integer)
{
    if (position.x != x || position.y != y || position.z != z)
    {
        moved = true;
        aabb_dirty = true;
    }
    this->old_position.x = this->position.x;
    this->old_position.y = this->position.y;
    this->old_position.z = this->position.z;
    this->old_position.integer = this->position.integer;
    this->position.x = x;
    this->position.y = y;
    this->position.z = z;
    this->position.integer = integer;

    // Automatically update 3D sprite position if it exists
    if (sprite_3d != nullptr)
    {
        sprite_3d->setPosition(position);
    }
}

void Entity::render(Draw *draw, Game *game)
{
    if (this->_render)
    {
        this->_render(this, draw, game);
    }
}

void Entity::set3DSpriteRotation(float rotation)
{
    sprite_rotation = rotation;
    if (sprite_3d != nullptr)
    {
        sprite_3d->setRotation(rotation);
        aabb_dirty = true;
    }
}

void Entity::set3DSpriteScale(float scale)
{
    sprite_scale = scale;
    if (sprite_3d != nullptr)
    {
        sprite_3d->setScale(scale);
        aabb_dirty = true;
    }
}

void Entity::start(Game *game)
{
    if (!game)
    {
        ENGINE_LOG_INFO("Entity::start called with null game pointer\n");
        return;
    }

    if (this->_start)
    {
        this->_start(this, game);
    }
    this->is_active = true;
}

void Entity::stop(Game *game)
{
    if (this->_stop)
    {
        this->_stop(this, game);
    }
    this->is_active = false;
}

void Entity::update(Game *game)
{
    if (this->_update)
    {
        this->_update(this, game);
    }

    // Update 3D sprite position if it exists
    if (has3DSprite())
    {
        update3DSpritePosition();
    }
    if (aabb_dirty)
        updateAABB();
}

void Entity::update3DSpritePosition()
{
    if (sprite_3d != nullptr && sprite_3d->getPosition() != position)
    {
        sprite_3d->setPosition(position);
        aabb_dirty = true;
    }
}

void Entity::updateAABB()
{
    if (has3DSprite())
    {
        bool has_corner = false;
        for (uint16_t i = 0; i < sprite_3d->getTriangleCount(); ++i)
        {
            Triangle3D triangle;
            if (!sprite_3d->getWorldTriangle(i, triangle))
                continue;
            for (int corner = 0; corner < 3; ++corner)
            {
                const float x = corner == 0 ? triangle.x1 : corner == 1 ? triangle.x2
                                                                        : triangle.x3;
                const float y = corner == 0 ? triangle.y1 : corner == 1 ? triangle.y2
                                                                        : triangle.y3;
                const float z = corner == 0 ? triangle.z1 : corner == 1 ? triangle.z2
                                                                        : triangle.z3;
                if (!has_corner)
                {
                    aabb_min = Vector(x, y, z);
                    aabb_max = aabb_min;
                    has_corner = true;
                    continue;
                }
                if (x < aabb_min.x)
                    aabb_min.x = x;
                if (y < aabb_min.y)
                    aabb_min.y = y;
                if (z < aabb_min.z)
                    aabb_min.z = z;
                if (x > aabb_max.x)
                    aabb_max.x = x;
                if (y > aabb_max.y)
                    aabb_max.y = y;
                if (z > aabb_max.z)
                    aabb_max.z = z;
            }
        }
        if (!has_corner)
        {
            aabb_min = position;
            aabb_max = position;
        }
    }
    else
    {
        aabb_min = position;
        aabb_max = Vector(position.x + size.x, position.y + size.y, position.z);
    }
    aabb_dirty = false;
}

void Entity::setBillboard(Billboard *asset, float height)
{
    billboard = asset;
    billboard_world_height = height;
    billboard_pose = 0;
}

void Entity::setBillboardPose(int pose)
{
    if (billboard && pose >= 0 && pose < billboard->num_poses)
        billboard_pose = pose;
}
