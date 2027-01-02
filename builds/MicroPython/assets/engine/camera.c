struct Camera
{
    struct Vector direction;
    float distance;
    float height;
    int perspective;
    struct Vector plane;
    struct Vector position;
};

int camera_init(struct Camera *c)
{
    c->direction.x = 1.0;
    c->direction.y = 0.0;
    c->direction.z = 0.0;
    c->direction.integer = 0;
    c->distance = 2.0;
    c->height = 1.6;
    c->perspective = 0;
    c->plane.x = 0.0;
    c->plane.y = 0.66;
    c->plane.z = 0.0;
    c->plane.integer = 0;
    c->position.x = 0.0;
    c->position.y = 0.0;
    c->position.z = 0.0;
    c->position.integer = 0;
    return 0;
}

int camera_position_set(struct Camera *c, float x, float y, float z, int integer)
{
    c->position.x = x;
    c->position.y = y;
    c->position.z = z;
    c->position.integer = integer;
    return 0;
}

int camera_move(struct Camera *c, float dx, float dy, float dz)
{
    c->position.x = c->position.x + dx;
    c->position.y = c->position.y + dy;
    c->position.z = c->position.z + dz;
    return 0;
}

float camera_get_height(struct Camera *c) { return c->height; }

#define CAMERA_FIRST_PERSON 0
#define CAMERA_THIRD_PERSON 1

int camera_direction_set(struct Camera *c, float x, float y, float z, int integer)
{
    c->direction.x = x;
    c->direction.y = y;
    c->direction.z = z;
    c->direction.integer = integer;
    return 0;
}

int camera_plane_set(struct Camera *c, float x, float y, float z, int integer)
{
    c->plane.x = x;
    c->plane.y = y;
    c->plane.z = z;
    c->plane.integer = integer;
    return 0;
}

int camera_set_height(struct Camera *c, float height)
{
    c->height = height;
    return 0;
}

int camera_set_distance(struct Camera *c, float distance)
{
    c->distance = distance;
    return 0;
}

int camera_set_perspective(struct Camera *c, int perspective)
{
    c->perspective = perspective;
    return 0;
}

int camera_get_position(struct Camera *c, struct Vector *out)
{
    out->x = c->position.x;
    out->y = c->position.y;
    out->z = c->position.z;
    out->integer = c->position.integer;
    return 0;
}

int camera_get_direction(struct Camera *c, struct Vector *out)
{
    out->x = c->direction.x;
    out->y = c->direction.y;
    out->z = c->direction.z;
    out->integer = c->direction.integer;
    return 0;
}

int camera_get_plane(struct Camera *c, struct Vector *out)
{
    out->x = c->plane.x;
    out->y = c->plane.y;
    out->z = c->plane.z;
    out->integer = c->plane.integer;
    return 0;
}

float camera_get_distance(struct Camera *c) { return c->distance; }

int camera_get_perspective(struct Camera *c) { return c->perspective; }

struct Camera *camera_new()
{
    struct Camera *c = (struct Camera *)malloc(sizeof(struct Camera));
    if (!c)
    {
        return 0;
    }
    camera_init(c);
    return c;
}

int camera_free(struct Camera *c)
{
    if (c)
    {
        free(c);
    }
    return 0;
}
