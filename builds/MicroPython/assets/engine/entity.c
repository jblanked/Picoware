#define ENTITY_IDLE 0
#define ENTITY_MOVING 1
#define ENTITY_MOVING_TO_START 2
#define ENTITY_MOVING_TO_END 3
#define ENTITY_ATTACKING 4
#define ENTITY_ATTACKED 5
#define ENTITY_DEAD 6
#define ENTITY_PLAYER 0
#define ENTITY_ENEMY 1
#define ENTITY_ICON 2
#define ENTITY_NPC 3
#define ENTITY_3D_SPRITE 4
#define SPRITE_3D_NONE 0
#define SPRITE_3D_HUMANOID 1
#define SPRITE_3D_TREE 2
#define SPRITE_3D_HOUSE 3
#define SPRITE_3D_PILLAR 4
#define SPRITE_3D_CUSTOM 5
#define BILLBOARD_MAX_DIRS 8
#define BILLBOARD_MAX_POSES 8

struct Billboard
{
    struct Image **dirs;
    int capacity;
    int num_dirs;
    int num_poses;
};

struct Entity
{
    char *name;
    struct Vector position;
    struct Vector old_position;
    int moved;
    struct Vector aabb_min;
    struct Vector aabb_max;
    int aabb_dirty;
    struct Vector direction;
    struct Vector plane;
    int is_player;
    struct Vector size;
    struct Image *sprite;
    struct Image *sprite_left;
    struct Image *sprite_right;
    int is_active;
    int is_visible;
    int type;
    int is_8bit;
    struct Sprite3D sprite_3d;
    int has_sprite_3d;
    int sprite_3d_type;
    float sprite_rotation;
    float sprite_scale;
    struct Billboard billboard;
    int billboard_pose;
    float billboard_world_height;
    int state;
    struct Vector start_position;
    struct Vector end_position;
    float move_timer;
    float elapsed_move_timer;
    float radius;
    float speed;
    float attack_timer;
    float elapsed_attack_timer;
    float strength;
    float health;
    float max_health;
    float level;
    float xp;
    float health_regen;
    float elapsed_health_regen;
};

int billboard_init(struct Billboard *b)
{
    b->dirs = (struct Image **)malloc(BILLBOARD_MAX_DIRS * sizeof(struct Image *));
    b->capacity = b->dirs ? BILLBOARD_MAX_DIRS : 0;
    int i = 0;
    while (i < b->capacity)
    {
        b->dirs[i] = 0;
        i++;
    }
    b->num_dirs = BILLBOARD_MAX_DIRS;
    b->num_poses = 1;
    return 0;
}

int billboard_alloc(struct Billboard *b, int directions, int poses)
{
    int needed = directions * poses;
    struct Image **next = (struct Image **)malloc(needed * sizeof(struct Image *));
    if (!next)
    {
        return 0;
    }
    int i = 0;
    while (i < needed)
    {
        next[i] = 0;
        i++;
    }
    int d = 0;
    while (d < directions && d < b->num_dirs)
    {
        int p = 0;
        while (p < poses && p < b->num_poses)
        {
            if (b->dirs)
            {
                next[d * poses + p] = b->dirs[d * b->num_poses + p];
            }
            p++;
        }
        d++;
    }
    if (b->dirs)
    {
        free(b->dirs);
    }
    b->dirs = next;
    b->capacity = needed;
    b->num_dirs = directions;
    b->num_poses = poses;
    return 1;
}

int billboard_free(struct Billboard *b)
{
    if (b->dirs)
    {
        free(b->dirs);
        b->dirs = 0;
    }
    b->capacity = 0;
    b->num_dirs = 0;
    b->num_poses = 0;
    return 0;
}

int img_size_invalid(struct Image *img)
{
    if (img->size.x < 1 || img->size.x > 1024 || img->size.y < 1 || img->size.y > 1024)
    {
        return 1;
    }
    if ((float)(int)img->size.x != img->size.x || (float)(int)img->size.y != img->size.y)
    {
        return 1;
    }
    return 0;
}

int billboard_set_direction_pose(struct Billboard *b, int dir, int pose, struct Image *image)
{
    if (dir < 0 || dir >= b->num_dirs || pose < 0 || pose >= b->num_poses)
    {
        return 0;
    }
    if (image && (!image_has_data(image) || img_size_invalid(image)))
    {
        return 0;
    }
    if (!b->dirs)
    {
        return 0;
    }
    b->dirs[dir * b->num_poses + pose] = image;
    return 1;
}

int billboard_set_counts(struct Billboard *b, int directions, int poses)
{
    if (directions < 1)
    {
        directions = 1;
    }
    if (directions > BILLBOARD_MAX_DIRS)
    {
        directions = BILLBOARD_MAX_DIRS;
    }
    if (poses < 1)
    {
        poses = 1;
    }
    if (poses > BILLBOARD_MAX_POSES)
    {
        poses = BILLBOARD_MAX_POSES;
    }
    if (directions * poses <= b->capacity && directions <= b->num_dirs && poses <= b->num_poses)
    {
        b->num_dirs = directions;
        b->num_poses = poses;
        return 0;
    }
    billboard_alloc(b, directions, poses);
    return 0;
}

int billboard_view_for_facing(struct Billboard *b, float angle, int pose, struct Image **out)
{
    float wrapped = fmodf(angle, 6.283185307179586);
    int dir = (int)(wrapped * b->num_dirs / 6.283185307179586 + 0.5);
    dir = (dir % b->num_dirs + b->num_dirs) % b->num_dirs;
    if (pose < 0)
    {
        pose = 0;
    }
    if (pose >= b->num_poses)
    {
        pose = b->num_poses - 1;
    }
    if (!b->dirs)
    {
        *out = 0;
        return 0;
    }
    *out = b->dirs[dir * b->num_poses + pose];
    return 1;
}

int entity_create_3d_sprite(struct Entity *e, int type, float height, float width, float rotation, int color)
{
    e->sprite_3d_type = type;
    e->sprite_rotation = rotation;
    sprite3d_init(&e->sprite_3d);
    if (type == SPRITE_3D_HUMANOID)
    {
        e->has_sprite_3d = sprite3d_initialize_as_humanoid(&e->sprite_3d, &e->position, height, rotation, color, 0);
    }
    else if (type == SPRITE_3D_TREE)
    {
        e->has_sprite_3d = sprite3d_initialize_as_tree(&e->sprite_3d, &e->position, height, color, 0);
    }
    else if (type == SPRITE_3D_HOUSE)
    {
        e->has_sprite_3d = sprite3d_initialize_as_house(&e->sprite_3d, &e->position, width, height, rotation, color, 0);
    }
    else if (type == SPRITE_3D_PILLAR)
    {
        e->has_sprite_3d = sprite3d_initialize_as_pillar(&e->sprite_3d, &e->position, height, width, color, 0);
    }
    else
    {
        e->has_sprite_3d = 0;
    }
    return e->has_sprite_3d;
}

int entity_init(struct Entity *e, char *name, int type, struct Vector *position, struct Vector *size, struct Image *sprite, struct Image *sprite_left, struct Image *sprite_right, int is_8bit, int sprite_3d_type, int sprite_3d_color)
{
    e->name = name;
    e->type = type;
    e->position.x = position->x;
    e->position.y = position->y;
    e->position.z = position->z;
    e->position.integer = position->integer;
    e->old_position.x = position->x;
    e->old_position.y = position->y;
    e->old_position.z = position->z;
    e->old_position.integer = position->integer;
    e->moved = 0;
    e->aabb_min.x = position->x;
    e->aabb_min.y = position->y;
    e->aabb_min.z = position->z;
    e->aabb_min.integer = position->integer;
    e->aabb_max.x = position->x;
    e->aabb_max.y = position->y;
    e->aabb_max.z = position->z;
    e->aabb_max.integer = position->integer;
    e->aabb_dirty = 1;
    e->direction.x = 1.0;
    e->direction.y = 0.0;
    e->direction.z = 0.0;
    e->direction.integer = 1;
    e->plane.x = 0.0;
    e->plane.y = 0.0;
    e->plane.z = 0.0;
    e->plane.integer = 0;
    e->size.x = size->x;
    e->size.y = size->y;
    e->size.z = size->z;
    e->size.integer = size->integer;
    e->sprite = sprite;
    e->sprite_left = sprite_left;
    e->sprite_right = sprite_right;
    e->is_active = 0;
    e->is_visible = 1;
    e->is_player = 0;
    e->is_8bit = is_8bit;
    e->has_sprite_3d = 0;
    e->sprite_3d_type = sprite_3d_type;
    e->sprite_rotation = 0.0;
    e->sprite_scale = 1.0;
    billboard_init(&e->billboard);
    e->billboard_pose = 0;
    e->billboard_world_height = 1.8;
    e->state = ENTITY_IDLE;
    e->start_position.x = position->x;
    e->start_position.y = position->y;
    e->start_position.z = position->z;
    e->start_position.integer = position->integer;
    e->end_position.x = position->x;
    e->end_position.y = position->y;
    e->end_position.z = position->z;
    e->end_position.integer = position->integer;
    e->move_timer = 0.0;
    e->elapsed_move_timer = 0.0;
    e->radius = size->x / 2;
    e->speed = 0.0;
    e->attack_timer = 0.0;
    e->elapsed_attack_timer = 0.0;
    e->strength = 0.0;
    e->health = 0.0;
    e->max_health = 0.0;
    e->level = 0.0;
    e->xp = 0.0;
    e->health_regen = 0.0;
    e->elapsed_health_regen = 0.0;
    if (sprite_3d_type != SPRITE_3D_NONE)
    {
        entity_create_3d_sprite(e, sprite_3d_type, size->y, size->x, 0.0, sprite_3d_color);
    }
    entity_update_aabb(e);
    return 0;
}

struct Entity *entity_new(char *name, int type, struct Vector *position, struct Vector *size, struct Image *sprite, struct Image *sprite_left, struct Image *sprite_right, int is_8bit, int sprite_3d_type, int sprite_3d_color)
{
    struct Entity *e = (struct Entity *)malloc(sizeof(struct Entity));
    if (!e)
    {
        return 0;
    }
    entity_init(e, name, type, position, size, sprite, sprite_left, sprite_right, is_8bit, sprite_3d_type, sprite_3d_color);
    return e;
}

int entity_free(struct Entity *e)
{
    if (!e)
    {
        return 0;
    }
    sprite3d_clear_triangles(&e->sprite_3d);
    billboard_free(&e->billboard);
    free(e);
    return 0;
}

int entity_position_get(struct Entity *e, struct Vector *out)
{
    out->x = e->position.x;
    out->y = e->position.y;
    out->z = e->position.z;
    out->integer = e->position.integer;
    return 0;
}

int entity_position_set(struct Entity *e, struct Vector *value)
{
    if (vector_ne(&e->position, value))
    {
        e->moved = 1;
        e->aabb_dirty = 1;
    }
    e->old_position.x = e->position.x;
    e->old_position.y = e->position.y;
    e->old_position.z = e->position.z;
    e->old_position.integer = e->position.integer;
    e->position.x = value->x;
    e->position.y = value->y;
    e->position.z = value->z;
    e->position.integer = value->integer;
    if (e->has_sprite_3d)
    {
        sprite3d_set_position(&e->sprite_3d, &e->position);
    }
    return 0;
}

int entity_position_set_coords(struct Entity *e, float x, float y, float z, int integer)
{
    if (e->position.x != x || e->position.y != y || e->position.z != z)
    {
        e->moved = 1;
        e->aabb_dirty = 1;
    }
    e->old_position.x = e->position.x;
    e->old_position.y = e->position.y;
    e->old_position.z = e->position.z;
    e->old_position.integer = e->position.integer;
    e->position.x = x;
    e->position.y = y;
    e->position.z = z;
    e->position.integer = integer;
    if (e->has_sprite_3d)
    {
        sprite3d_position_set(&e->sprite_3d, x, y, z);
    }
    return 0;
}

int entity_has_changed_position(struct Entity *e)
{
    if (e->position.x != e->old_position.x || e->position.y != e->old_position.y)
    {
        return 1;
    }
    return 0;
}

int entity_has_3d_sprite(struct Entity *e)
{
    if (e->has_sprite_3d && e->sprite_3d_type != SPRITE_3D_NONE)
    {
        return 1;
    }
    return 0;
}

int entity_set_3d_sprite_rotation(struct Entity *e, float rotation)
{
    e->sprite_rotation = rotation;
    if (e->has_sprite_3d)
    {
        sprite3d_set_rotation(&e->sprite_3d, rotation);
        e->aabb_dirty = 1;
    }
    return 0;
}

int entity_set_3d_sprite_scale(struct Entity *e, float scale)
{
    e->sprite_scale = scale;
    if (e->has_sprite_3d)
    {
        sprite3d_set_scale(&e->sprite_3d, scale);
        e->aabb_dirty = 1;
    }
    return 0;
}

int entity_update_3d_sprite_position(struct Entity *e)
{
    struct Vector sprite_pos;
    sprite3d_get_position(&e->sprite_3d, &sprite_pos);
    if (e->has_sprite_3d && vector_ne(&sprite_pos, &e->position))
    {
        sprite3d_set_position(&e->sprite_3d, &e->position);
        e->aabb_dirty = 1;
    }
    return 0;
}

int entity_update_aabb(struct Entity *e)
{
    if (entity_has_3d_sprite(e))
    {
        int has_corner = 0;
        int i = 0;
        struct Triangle3D t;
        while (i < sprite3d_get_count(&e->sprite_3d))
        {
            if (sprite3d_get_world_triangle(&e->sprite_3d, i, &t))
            {
                if (!has_corner)
                {
                    e->aabb_min.x = t.x1;
                    e->aabb_min.y = t.y1;
                    e->aabb_min.z = t.z1;
                    e->aabb_max.x = t.x1;
                    e->aabb_max.y = t.y1;
                    e->aabb_max.z = t.z1;
                    has_corner = 1;
                }
                if (t.x1 < e->aabb_min.x)
                    e->aabb_min.x = t.x1;
                if (t.y1 < e->aabb_min.y)
                    e->aabb_min.y = t.y1;
                if (t.z1 < e->aabb_min.z)
                    e->aabb_min.z = t.z1;
                if (t.x1 > e->aabb_max.x)
                    e->aabb_max.x = t.x1;
                if (t.y1 > e->aabb_max.y)
                    e->aabb_max.y = t.y1;
                if (t.z1 > e->aabb_max.z)
                    e->aabb_max.z = t.z1;
                if (t.x2 < e->aabb_min.x)
                    e->aabb_min.x = t.x2;
                if (t.y2 < e->aabb_min.y)
                    e->aabb_min.y = t.y2;
                if (t.z2 < e->aabb_min.z)
                    e->aabb_min.z = t.z2;
                if (t.x2 > e->aabb_max.x)
                    e->aabb_max.x = t.x2;
                if (t.y2 > e->aabb_max.y)
                    e->aabb_max.y = t.y2;
                if (t.z2 > e->aabb_max.z)
                    e->aabb_max.z = t.z2;
                if (t.x3 < e->aabb_min.x)
                    e->aabb_min.x = t.x3;
                if (t.y3 < e->aabb_min.y)
                    e->aabb_min.y = t.y3;
                if (t.z3 < e->aabb_min.z)
                    e->aabb_min.z = t.z3;
                if (t.x3 > e->aabb_max.x)
                    e->aabb_max.x = t.x3;
                if (t.y3 > e->aabb_max.y)
                    e->aabb_max.y = t.y3;
                if (t.z3 > e->aabb_max.z)
                    e->aabb_max.z = t.z3;
            }
            i++;
        }
        if (!has_corner)
        {
            e->aabb_min.x = e->position.x;
            e->aabb_min.y = e->position.y;
            e->aabb_min.z = e->position.z;
            e->aabb_max.x = e->position.x;
            e->aabb_max.y = e->position.y;
            e->aabb_max.z = e->position.z;
        }
    }
    else
    {
        e->aabb_min.x = e->position.x;
        e->aabb_min.y = e->position.y;
        e->aabb_min.z = e->position.z;
        e->aabb_max.x = e->position.x + e->size.x;
        e->aabb_max.y = e->position.y + e->size.y;
        e->aabb_max.z = e->position.z;
    }
    e->aabb_dirty = 0;
    return 0;
}

int entity_start(struct Entity *e)
{
    e->is_active = 1;
    return 0;
}

int entity_stop(struct Entity *e)
{
    e->is_active = 0;
    return 0;
}

int entity_update(struct Entity *e)
{
    if (entity_has_3d_sprite(e))
    {
        entity_update_3d_sprite_position(e);
    }
    if (e->aabb_dirty)
    {
        entity_update_aabb(e);
    }
    return 0;
}

int entity_render(struct Entity *e)
{
    return 0;
}

int entity_collision(struct Entity *e, struct Entity *other)
{
    return 0;
}

int entity_set_billboard(struct Entity *e, float height)
{
    e->billboard_world_height = height;
    e->billboard_pose = 0;
    return 0;
}

int entity_set_billboard_pose(struct Entity *e, int pose)
{
    if (pose >= 0 && pose < e->billboard.num_poses)
    {
        e->billboard_pose = pose;
    }
    return 0;
}

int entity_set_name(struct Entity *e, char *name)
{
    e->name = name;
    return 0;
}
int entity_set_type(struct Entity *e, int type)
{
    e->type = type;
    return 0;
}
int entity_set_size(struct Entity *e, struct Vector *size)
{
    e->size.x = size->x;
    e->size.y = size->y;
    e->size.z = size->z;
    e->size.integer = size->integer;
    return 0;
}
int entity_set_is_active(struct Entity *e, int value)
{
    e->is_active = value;
    return 0;
}
int entity_set_is_visible(struct Entity *e, int value)
{
    e->is_visible = value;
    return 0;
}
int entity_set_is_player(struct Entity *e, int value)
{
    e->is_player = value;
    return 0;
}
int entity_set_is_8bit(struct Entity *e, int value)
{
    e->is_8bit = value;
    return 0;
}
int entity_set_direction(struct Entity *e, struct Vector *value)
{
    e->direction.x = value->x;
    e->direction.y = value->y;
    e->direction.z = value->z;
    e->direction.integer = value->integer;
    return 0;
}
int entity_set_plane(struct Entity *e, struct Vector *value)
{
    e->plane.x = value->x;
    e->plane.y = value->y;
    e->plane.z = value->z;
    e->plane.integer = value->integer;
    return 0;
}
int entity_set_state(struct Entity *e, int state)
{
    e->state = state;
    return 0;
}
int entity_set_start_position(struct Entity *e, struct Vector *value)
{
    e->start_position.x = value->x;
    e->start_position.y = value->y;
    e->start_position.z = value->z;
    e->start_position.integer = value->integer;
    return 0;
}
int entity_set_end_position(struct Entity *e, struct Vector *value)
{
    e->end_position.x = value->x;
    e->end_position.y = value->y;
    e->end_position.z = value->z;
    e->end_position.integer = value->integer;
    return 0;
}
int entity_set_move_timer(struct Entity *e, float value)
{
    e->move_timer = value;
    return 0;
}
int entity_set_elapsed_move_timer(struct Entity *e, float value)
{
    e->elapsed_move_timer = value;
    return 0;
}
int entity_set_radius(struct Entity *e, float value)
{
    e->radius = value;
    return 0;
}
int entity_set_speed(struct Entity *e, float value)
{
    e->speed = value;
    return 0;
}
int entity_set_attack_timer(struct Entity *e, float value)
{
    e->attack_timer = value;
    return 0;
}
int entity_set_elapsed_attack_timer(struct Entity *e, float value)
{
    e->elapsed_attack_timer = value;
    return 0;
}
int entity_set_strength(struct Entity *e, float value)
{
    e->strength = value;
    return 0;
}
int entity_set_health(struct Entity *e, float value)
{
    e->health = value;
    return 0;
}
int entity_set_max_health(struct Entity *e, float value)
{
    e->max_health = value;
    return 0;
}
int entity_set_level(struct Entity *e, float value)
{
    e->level = value;
    return 0;
}
int entity_set_xp(struct Entity *e, float value)
{
    e->xp = value;
    return 0;
}
int entity_set_health_regen(struct Entity *e, float value)
{
    e->health_regen = value;
    return 0;
}
int entity_set_elapsed_health_regen(struct Entity *e, float value)
{
    e->elapsed_health_regen = value;
    return 0;
}
void entity_set_sprite(struct Entity *e, struct Image *sprite)
{
    e->sprite = sprite;
}
void entity_set_sprite_left(struct Entity *e, struct Image *sprite)
{
    e->sprite_left = sprite;
}
void entity_set_sprite_right(struct Entity *e, struct Image *sprite)
{
    e->sprite_right = sprite;
}
