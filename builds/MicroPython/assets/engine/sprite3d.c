#define SPRITE3D_INITIAL_TRIANGLES 8
#define SPRITE3D_HUMANOID 0
#define SPRITE3D_TREE 1
#define SPRITE3D_HOUSE 2
#define SPRITE3D_PILLAR 3
#define SPRITE3D_CUSTOM 4

struct Sprite3D
{
    int active;
    struct Vector position;
    float rotation_y;
    float scale_factor;
    int depth_sort_enabled;
    int triangle_count;
    int triangle_capacity;
    struct Triangle3D *triangles;
    int type;
};

int shade_color_565(int color, float factor)
{
    int r = ((color >> 11) & 31) * factor;
    int g = ((color >> 5) & 63) * factor;
    int b = (color & 31) * factor;
    if (r > 31)
    {
        r = 31;
    }
    if (g > 63)
    {
        g = 63;
    }
    if (b > 31)
    {
        b = 31;
    }
    return (r << 11) | (g << 5) | b;
}

int sprite3d_copy_triangle(struct Triangle3D *out, struct Triangle3D *src)
{
    out->x1 = src->x1;
    out->y1 = src->y1;
    out->z1 = src->z1;
    out->x2 = src->x2;
    out->y2 = src->y2;
    out->z2 = src->z2;
    out->x3 = src->x3;
    out->y3 = src->y3;
    out->z3 = src->z3;
    out->color = src->color;
    out->wireframe = src->wireframe;
    return 0;
}

void sprite3d_init(struct Sprite3D *s)
{
    s->active = 0;
    s->position.x = 0.0;
    s->position.y = 0.0;
    s->position.z = 0.0;
    s->position.integer = 0;
    s->rotation_y = 0.0;
    s->scale_factor = 1.0;
    s->depth_sort_enabled = 0;
    s->triangle_count = 0;
    s->triangle_capacity = 0;
    s->triangles = 0;
    s->type = SPRITE3D_CUSTOM;
}

int sprite3d_grow_triangles(struct Sprite3D *s, int needed)
{
    if (needed <= s->triangle_capacity)
    {
        return 1;
    }
    int new_capacity = s->triangle_capacity ? s->triangle_capacity : SPRITE3D_INITIAL_TRIANGLES;
    while (new_capacity < needed)
    {
        new_capacity *= 2;
    }
    struct Triangle3D *next = (struct Triangle3D *)malloc(new_capacity * sizeof(struct Triangle3D));
    if (!next)
    {
        return 0;
    }
    if (s->triangles && s->triangle_count > 0)
    {
        memcpy(next, s->triangles, s->triangle_count * sizeof(struct Triangle3D));
    }
    if (s->triangles)
    {
        free(s->triangles);
    }
    s->triangles = next;
    s->triangle_capacity = new_capacity;
    return 1;
}

int sprite3d_reserve_triangles(struct Sprite3D *s, int count)
{
    return sprite3d_grow_triangles(s, count);
}

int sprite3d_reserve_extra(struct Sprite3D *s, int extra)
{
    return sprite3d_grow_triangles(s, s->triangle_count + extra);
}

int sprite3d_add_triangle(struct Sprite3D *s, struct Triangle3D *t)
{
    if (!sprite3d_grow_triangles(s, s->triangle_count + 1))
    {
        return 0;
    }
    sprite3d_copy_triangle(&s->triangles[s->triangle_count], t);
    s->triangle_count++;
    return 1;
}

int sprite3d_add_triangle_coords(struct Sprite3D *s, float x1, float y1, float z1, float x2, float y2, float z2, float x3, float y3, float z3, int color, int wireframe)
{
    if (!sprite3d_grow_triangles(s, s->triangle_count + 1))
    {
        return 0;
    }
    s->triangles[s->triangle_count].x1 = x1;
    s->triangles[s->triangle_count].y1 = y1;
    s->triangles[s->triangle_count].z1 = z1;
    s->triangles[s->triangle_count].x2 = x2;
    s->triangles[s->triangle_count].y2 = y2;
    s->triangles[s->triangle_count].z2 = z2;
    s->triangles[s->triangle_count].x3 = x3;
    s->triangles[s->triangle_count].y3 = y3;
    s->triangles[s->triangle_count].z3 = z3;
    s->triangles[s->triangle_count].color = color;
    s->triangles[s->triangle_count].wireframe = wireframe;
    s->triangle_count++;
    return 1;
}

void sprite3d_clear(struct Sprite3D *s)
{
    if (s->triangles)
    {
        free(s->triangles);
        s->triangles = 0;
    }
    s->triangle_count = 0;
    s->triangle_capacity = 0;
}

void sprite3d_clear_triangles(struct Sprite3D *s)
{
    if (s->triangles)
    {
        free(s->triangles);
        s->triangles = 0;
    }
    s->triangle_count = 0;
    s->triangle_capacity = 0;
}

void sprite3d_free(struct Sprite3D *s)
{
    sprite3d_clear_triangles(s);
}

void sprite3d_transform_vertex(struct Vector *out, struct Sprite3D *s, float x, float y, float z, float cos_a, float sin_a)
{
    x = x * s->scale_factor;
    y = y * s->scale_factor;
    z = z * s->scale_factor;
    float original_x = x;
    x = original_x * cos_a - z * sin_a;
    z = original_x * sin_a + z * cos_a;
    out->x = x + s->position.x;
    out->y = y + s->position.z;
    out->z = z + s->position.y;
    out->integer = 0;
}

int sprite3d_bake_transform(struct Sprite3D *s)
{
    if (s->rotation_y == 0.0 && s->scale_factor == 1.0)
    {
        return 1;
    }
    float cos_a = cosf(s->rotation_y);
    float sin_a = sinf(s->rotation_y);
    int i = 0;
    struct Triangle3D t;
    float ox = 0.0;
    while (i < s->triangle_count)
    {
        sprite3d_copy_triangle(&t, &s->triangles[i]);
        t.x1 = t.x1 * s->scale_factor;
        t.y1 = t.y1 * s->scale_factor;
        t.z1 = t.z1 * s->scale_factor;
        ox = t.x1;
        t.x1 = ox * cos_a - t.z1 * sin_a;
        t.z1 = ox * sin_a + t.z1 * cos_a;
        t.x2 = t.x2 * s->scale_factor;
        t.y2 = t.y2 * s->scale_factor;
        t.z2 = t.z2 * s->scale_factor;
        ox = t.x2;
        t.x2 = ox * cos_a - t.z2 * sin_a;
        t.z2 = ox * sin_a + t.z2 * cos_a;
        t.x3 = t.x3 * s->scale_factor;
        t.y3 = t.y3 * s->scale_factor;
        t.z3 = t.z3 * s->scale_factor;
        ox = t.x3;
        t.x3 = ox * cos_a - t.z3 * sin_a;
        t.z3 = ox * sin_a + t.z3 * cos_a;
        sprite3d_copy_triangle(&s->triangles[i], &t);
        i++;
    }
    s->rotation_y = 0.0;
    s->scale_factor = 1.0;
    return 1;
}

int sprite3d_create_cube(struct Sprite3D *s, float x, float y, float z, float width, float height, float depth, int color, int wireframe)
{
    if (!sprite3d_reserve_extra(s, 8))
    {
        return 0;
    }
    float hw = width * 0.5;
    float hh = height * 0.5;
    float hd = depth * 0.5;
    if (!sprite3d_add_triangle_coords(s, x - hw, y - hh, z + hd, x + hw, y - hh, z + hd, x + hw, y + hh, z + hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x - hw, y - hh, z + hd, x + hw, y + hh, z + hd, x - hw, y + hh, z + hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x + hw, y - hh, z - hd, x - hw, y - hh, z - hd, x - hw, y + hh, z - hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x + hw, y - hh, z - hd, x - hw, y + hh, z - hd, x + hw, y + hh, z - hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x + hw, y - hh, z + hd, x + hw, y - hh, z - hd, x + hw, y + hh, z - hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x + hw, y - hh, z + hd, x + hw, y + hh, z - hd, x + hw, y + hh, z + hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x - hw, y - hh, z - hd, x - hw, y - hh, z + hd, x - hw, y + hh, z + hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x - hw, y - hh, z - hd, x - hw, y + hh, z + hd, x - hw, y + hh, z - hd, color, wireframe))
    {
        return 0;
    }
    return 1;
}

int sprite3d_create_cylinder(struct Sprite3D *s, float x, float y, float z, float radius, float height, int segments, int color, int wireframe)
{
    float hh = height * 0.5;
    if (segments > 6)
    {
        segments = 6;
    }
    if (!sprite3d_reserve_extra(s, segments * 2))
    {
        return 0;
    }
    int i = 0;
    float angle1 = 0.0;
    float angle2 = 0.0;
    float x1 = 0.0;
    float z1 = 0.0;
    float x2 = 0.0;
    float z2 = 0.0;
    while (i < segments)
    {
        angle1 = (float)i * 6.283185307179586 / segments;
        angle2 = (float)(i + 1) * 6.283185307179586 / segments;
        x1 = x + radius * cosf(angle1);
        z1 = z + radius * sinf(angle1);
        x2 = x + radius * cosf(angle2);
        z2 = z + radius * sinf(angle2);
        if (!sprite3d_add_triangle_coords(s, x1, y - hh, z1, x2, y - hh, z2, x2, y + hh, z2, color, wireframe))
        {
            return 0;
        }
        if (!sprite3d_add_triangle_coords(s, x1, y - hh, z1, x2, y + hh, z2, x1, y + hh, z1, color, wireframe))
        {
            return 0;
        }
        i++;
    }
    return 1;
}

int sprite3d_create_sphere(struct Sprite3D *s, float x, float y, float z, float radius, int segments, int color, int wireframe)
{
    if (segments > 4)
    {
        segments = 4;
    }
    if (!sprite3d_reserve_extra(s, 8))
    {
        return 0;
    }
    int lat = 0;
    int lon = 0;
    float theta1 = 0.0;
    float theta2 = 0.0;
    float phi1 = 0.0;
    float phi2 = 0.0;
    float x1 = 0.0;
    float y1 = 0.0;
    float z1 = 0.0;
    float x2 = 0.0;
    float y2 = 0.0;
    float z2 = 0.0;
    float x3 = 0.0;
    float y3 = 0.0;
    float z3 = 0.0;
    float x4 = 0.0;
    float y4 = 0.0;
    float z4 = 0.0;
    while (lat < segments / 2)
    {
        theta1 = (float)lat * 3.14159265358979 / (segments / 2);
        theta2 = (float)(lat + 1) * 3.14159265358979 / (segments / 2);
        lon = 0;
        while (lon < segments)
        {
            phi1 = (float)lon * 6.283185307179586 / segments;
            phi2 = (float)(lon + 1) * 6.283185307179586 / segments;
            x1 = x + radius * sinf(theta1) * cosf(phi1);
            y1 = y + radius * cosf(theta1);
            z1 = z + radius * sinf(theta1) * sinf(phi1);
            x2 = x + radius * sinf(theta1) * cosf(phi2);
            y2 = y + radius * cosf(theta1);
            z2 = z + radius * sinf(theta1) * sinf(phi2);
            x3 = x + radius * sinf(theta2) * cosf(phi1);
            y3 = y + radius * cosf(theta2);
            z3 = z + radius * sinf(theta2) * sinf(phi1);
            x4 = x + radius * sinf(theta2) * cosf(phi2);
            y4 = y + radius * cosf(theta2);
            z4 = z + radius * sinf(theta2) * sinf(phi2);
            if (lat > 0)
            {
                if (!sprite3d_add_triangle_coords(s, x1, y1, z1, x2, y2, z2, x3, y3, z3, color, wireframe))
                {
                    return 0;
                }
            }
            if (lat < segments / 2 - 1)
            {
                if (!sprite3d_add_triangle_coords(s, x2, y2, z2, x4, y4, z4, x3, y3, z3, color, wireframe))
                {
                    return 0;
                }
            }
            lon++;
        }
        lat++;
    }
    return 1;
}

int sprite3d_create_triangular_prism(struct Sprite3D *s, float x, float y, float z, float width, float height, float depth, int color, int wireframe)
{
    if (!sprite3d_reserve_extra(s, 8))
    {
        return 0;
    }
    float hw = width * 0.5;
    float hh = height * 0.5;
    float hd = depth * 0.5;
    if (!sprite3d_add_triangle_coords(s, x - hw, y - hh, z + hd, x + hw, y - hh, z + hd, x, y + hh, z + hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x + hw, y - hh, z - hd, x - hw, y - hh, z - hd, x, y + hh, z - hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x - hw, y - hh, z - hd, x + hw, y - hh, z - hd, x + hw, y - hh, z + hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x - hw, y - hh, z - hd, x + hw, y - hh, z + hd, x - hw, y - hh, z + hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x - hw, y - hh, z + hd, x, y + hh, z + hd, x, y + hh, z - hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x - hw, y - hh, z + hd, x, y + hh, z - hd, x - hw, y - hh, z - hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x, y + hh, z + hd, x + hw, y - hh, z + hd, x + hw, y - hh, z - hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x, y + hh, z + hd, x + hw, y - hh, z - hd, x, y + hh, z - hd, color, wireframe))
    {
        return 0;
    }
    return 1;
}

int sprite3d_create_wall(struct Sprite3D *s, float x, float y, float z, float width, float height, float depth, int color, int wireframe)
{
    if (!sprite3d_reserve_extra(s, 12))
    {
        return 0;
    }
    float hw = width / 2;
    float hh = height / 2;
    float hd = depth / 2;
    if (!sprite3d_add_triangle_coords(s, x - hw, y - hh, z + hd, x + hw, y - hh, z + hd, x + hw, y + hh, z + hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x - hw, y - hh, z + hd, x + hw, y + hh, z + hd, x - hw, y + hh, z + hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x + hw, y - hh, z - hd, x - hw, y - hh, z - hd, x - hw, y + hh, z - hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x + hw, y - hh, z - hd, x - hw, y + hh, z - hd, x + hw, y + hh, z - hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x - hw, y - hh, z - hd, x - hw, y - hh, z + hd, x - hw, y + hh, z + hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x - hw, y - hh, z - hd, x - hw, y + hh, z + hd, x - hw, y + hh, z - hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x + hw, y - hh, z + hd, x + hw, y - hh, z - hd, x + hw, y + hh, z - hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x + hw, y - hh, z + hd, x + hw, y + hh, z - hd, x + hw, y + hh, z + hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x - hw, y + hh, z + hd, x + hw, y + hh, z + hd, x + hw, y + hh, z - hd, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_add_triangle_coords(s, x - hw, y + hh, z + hd, x + hw, y + hh, z - hd, x - hw, y + hh, z - hd, color, wireframe))
    {
        return 0;
    }
    return 1;
}

int sprite3d_create_house(struct Sprite3D *s, float width, float height, int color, int wireframe)
{
    sprite3d_clear_triangles(s);
    s->type = SPRITE3D_HOUSE;
    if (!sprite3d_reserve_extra(s, 16))
    {
        return 0;
    }
    float wall_height = height * 0.7;
    float roof_height = height * 0.3;
    float house_width = width * 1.3;
    float house_depth = width * 1.1;
    if (!sprite3d_create_cube(s, 0.0, wall_height / 2, 0.0, house_width, wall_height, house_depth, color, wireframe))
    {
        return 0;
    }
    return sprite3d_create_triangular_prism(s, 0.0, wall_height + roof_height / 2, 0.0, house_width, roof_height, house_depth, shade_color_565(color, 0.6), wireframe);
}

int sprite3d_create_humanoid(struct Sprite3D *s, float height, int color, int wireframe)
{
    sprite3d_clear_triangles(s);
    s->type = SPRITE3D_HUMANOID;
    if (!sprite3d_reserve_extra(s, 48))
    {
        return 0;
    }
    float head_radius = height * 0.12;
    float torso_width = height * 0.20;
    float torso_height = height * 0.35;
    float leg_height = height * 0.45;
    float arm_length = height * 0.25;
    if (!sprite3d_create_sphere(s, 0.0, height - head_radius, 0.0, head_radius, 4, shade_color_565(color, 1.25), wireframe))
    {
        return 0;
    }
    if (!sprite3d_create_cube(s, 0.0, leg_height + torso_height / 2, 0.0, torso_width, torso_height, torso_width * 0.8, color, wireframe))
    {
        return 0;
    }
    float arm_width = torso_width * 0.35;
    float arm_y = leg_height + torso_height - arm_length / 2;
    int arm_color = shade_color_565(color, 0.75);
    if (!sprite3d_create_cube(s, -torso_width * 0.8, arm_y, 0.0, arm_width, arm_length, arm_width, arm_color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_create_cube(s, torso_width * 0.8, arm_y, 0.0, arm_width, arm_length, arm_width, arm_color, wireframe))
    {
        return 0;
    }
    float leg_width = torso_width * 0.45;
    int leg_color = shade_color_565(color, 0.55);
    if (!sprite3d_create_cube(s, -leg_width * 0.7, leg_height / 2, 0.0, leg_width, leg_height, leg_width, leg_color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_create_cube(s, leg_width * 0.7, leg_height / 2, 0.0, leg_width, leg_height, leg_width, leg_color, wireframe))
    {
        return 0;
    }
    return 1;
}

int sprite3d_create_pillar(struct Sprite3D *s, float height, float radius, int color, int wireframe)
{
    sprite3d_clear_triangles(s);
    s->type = SPRITE3D_PILLAR;
    if (!sprite3d_reserve_extra(s, 28))
    {
        return 0;
    }
    float pillar_radius = radius * 1.5;
    if (!sprite3d_create_cylinder(s, 0.0, height / 2, 0.0, pillar_radius, height, 6, color, wireframe))
    {
        return 0;
    }
    if (!sprite3d_create_cylinder(s, 0.0, pillar_radius * 0.4, 0.0, pillar_radius * 1.4, pillar_radius * 0.8, 4, color, wireframe))
    {
        return 0;
    }
    return sprite3d_create_cylinder(s, 0.0, height - pillar_radius * 0.4, 0.0, pillar_radius * 1.4, pillar_radius * 0.8, 4, color, wireframe);
}

int sprite3d_create_tree(struct Sprite3D *s, float height, int color, int wireframe)
{
    sprite3d_clear_triangles(s);
    s->type = SPRITE3D_TREE;
    if (!sprite3d_reserve_extra(s, 16))
    {
        return 0;
    }
    float trunk_width = height * 0.18;
    float trunk_height = height * 0.4;
    float crown_width = height * 0.65;
    float crown_height = height * 0.6;
    if (!sprite3d_create_cube(s, 0.0, trunk_height / 2, 0.0, trunk_width, trunk_height, trunk_width, 0x9A60, wireframe))
    {
        return 0;
    }
    return sprite3d_create_cube(s, 0.0, trunk_height + crown_height / 2, 0.0, crown_width, crown_height, crown_width, color, wireframe);
}

int sprite3d_initialize_as_house(struct Sprite3D *s, struct Vector *pos, float width, float height, float rot, int color, int wireframe)
{
    s->position.x = pos->x;
    s->position.y = pos->y;
    s->position.z = pos->z;
    s->position.integer = pos->integer;
    s->rotation_y = rot;
    s->active = 1;
    return sprite3d_create_house(s, width, height, color, wireframe);
}

int sprite3d_initialize_as_humanoid(struct Sprite3D *s, struct Vector *pos, float height, float rot, int color, int wireframe)
{
    s->position.x = pos->x;
    s->position.y = pos->y;
    s->position.z = pos->z;
    s->position.integer = pos->integer;
    s->rotation_y = rot;
    s->active = 1;
    return sprite3d_create_humanoid(s, height, color, wireframe);
}

int sprite3d_initialize_as_pillar(struct Sprite3D *s, struct Vector *pos, float height, float radius, int color, int wireframe)
{
    s->position.x = pos->x;
    s->position.y = pos->y;
    s->position.z = pos->z;
    s->position.integer = pos->integer;
    s->rotation_y = 0.0;
    s->active = 1;
    return sprite3d_create_pillar(s, height, radius, color, wireframe);
}

int sprite3d_initialize_as_tree(struct Sprite3D *s, struct Vector *pos, float height, int color, int wireframe)
{
    s->position.x = pos->x;
    s->position.y = pos->y;
    s->position.z = pos->z;
    s->position.integer = pos->integer;
    s->rotation_y = 0.0;
    s->active = 1;
    return sprite3d_create_tree(s, height, color, wireframe);
}

int sprite3d_get_triangle(struct Sprite3D *s, int index, struct Triangle3D *out)
{
    if (index < 0 || index >= s->triangle_count)
    {
        return 0;
    }
    sprite3d_copy_triangle(out, &s->triangles[index]);
    return 1;
}

int sprite3d_get_world_triangle(struct Sprite3D *s, int index, struct Triangle3D *out)
{
    if (index < 0 || index >= s->triangle_count)
    {
        return 0;
    }
    sprite3d_copy_triangle(out, &s->triangles[index]);
    if (s->rotation_y == 0.0 && s->scale_factor == 1.0)
    {
        out->x1 += s->position.x;
        out->y1 += s->position.z;
        out->z1 += s->position.y;
        out->x2 += s->position.x;
        out->y2 += s->position.z;
        out->z2 += s->position.y;
        out->x3 += s->position.x;
        out->y3 += s->position.z;
        out->z3 += s->position.y;
        return 1;
    }
    float cos_a = cosf(s->rotation_y);
    float sin_a = sinf(s->rotation_y);
    struct Vector v;
    sprite3d_transform_vertex(&v, s, out->x1, out->y1, out->z1, cos_a, sin_a);
    out->x1 = v.x;
    out->y1 = v.y;
    out->z1 = v.z;
    sprite3d_transform_vertex(&v, s, out->x2, out->y2, out->z2, cos_a, sin_a);
    out->x2 = v.x;
    out->y2 = v.y;
    out->z2 = v.z;
    sprite3d_transform_vertex(&v, s, out->x3, out->y3, out->z3, cos_a, sin_a);
    out->x3 = v.x;
    out->y3 = v.y;
    out->z3 = v.z;
    return 1;
}

int sprite3d_get_world_triangles(struct Sprite3D *s, int first, struct Triangle3D *out, int count)
{
    if (!out || first < 0 || count <= 0 || first + count > s->triangle_count)
    {
        return 0;
    }
    int i = 0;
    while (i < count)
    {
        if (!sprite3d_get_world_triangle(s, first + i, &out[i]))
        {
            return 0;
        }
        i++;
    }
    return 1;
}

int sprite3d_get_transformed_triangle(struct Sprite3D *s, int index, struct Vector *camera_pos, struct Triangle3D *out, float camera_height)
{
    if (!sprite3d_get_world_triangle(s, index, out))
    {
        return 0;
    }
    float e1x = out->x2 - out->x1;
    float e1y = out->y2 - out->y1;
    float e1z = out->z2 - out->z1;
    float e2x = out->x3 - out->x1;
    float e2y = out->y3 - out->y1;
    float e2z = out->z3 - out->z1;
    float nx = e1y * e2z - e1z * e2y;
    float ny = e1z * e2x - e1x * e2z;
    float nz = e1x * e2y - e1y * e2x;
    float cx = (out->x1 + out->x2 + out->x3) / 3.0;
    float cy = (out->y1 + out->y2 + out->y3) / 3.0;
    float cz = (out->z1 + out->z2 + out->z3) / 3.0;
    float dot = nx * (camera_pos->x - cx) + ny * (camera_height - cy) + nz * (camera_pos->y - cz);
    if (dot > 0.0)
    {
        return 1;
    }
    return 0;
}

int sprite3d_update_triangle(struct Sprite3D *s, int index, struct Triangle3D *t)
{
    if (index < 0 || index >= s->triangle_count)
    {
        return 0;
    }
    sprite3d_copy_triangle(&s->triangles[index], t);
    return 1;
}

int sprite3d_update_triangle_coords(struct Sprite3D *s, int index, float x1, float y1, float z1, float x2, float y2, float z2, float x3, float y3, float z3, int color, int wireframe)
{
    if (index < 0 || index >= s->triangle_count)
    {
        return 0;
    }
    s->triangles[index].x1 = x1;
    s->triangles[index].y1 = y1;
    s->triangles[index].z1 = z1;
    s->triangles[index].x2 = x2;
    s->triangles[index].y2 = y2;
    s->triangles[index].z2 = z2;
    s->triangles[index].x3 = x3;
    s->triangles[index].y3 = y3;
    s->triangles[index].z3 = z3;
    s->triangles[index].color = color;
    s->triangles[index].wireframe = wireframe;
    return 1;
}

int sprite3d_set_wireframe(struct Sprite3D *s, int wireframe)
{
    int i = 0;
    while (i < s->triangle_count)
    {
        s->triangles[i].wireframe = wireframe;
        i++;
    }
    return 0;
}

int sprite3d_position_set(struct Sprite3D *s, float x, float y, float z)
{
    s->position.x = x;
    s->position.y = y;
    s->position.z = z;
    return 0;
}

int sprite3d_set_position(struct Sprite3D *s, struct Vector *pos)
{
    s->position.x = pos->x;
    s->position.y = pos->y;
    s->position.z = pos->z;
    s->position.integer = pos->integer;
    return 0;
}

int sprite3d_set_rotation(struct Sprite3D *s, float rot)
{
    s->rotation_y = rot;
    return 0;
}
int sprite3d_set_scale(struct Sprite3D *s, float scale)
{
    s->scale_factor = scale;
    return 0;
}
int sprite3d_set_active(struct Sprite3D *s, int state)
{
    s->active = state;
    return 0;
}
int sprite3d_set_depth_sort_enabled(struct Sprite3D *s, int enabled)
{
    s->depth_sort_enabled = enabled;
    return 0;
}

int sprite3d_get_position(struct Sprite3D *s, struct Vector *out)
{
    out->x = s->position.x;
    out->y = s->position.y;
    out->z = s->position.z;
    out->integer = s->position.integer;
    return 0;
}

float sprite3d_get_rotation(struct Sprite3D *s) { return s->rotation_y; }
float sprite3d_get_scale(struct Sprite3D *s) { return s->scale_factor; }
int sprite3d_get_count(struct Sprite3D *s) { return s->triangle_count; }
int sprite3d_get_type(struct Sprite3D *s) { return s->type; }
int sprite3d_is_active(struct Sprite3D *s) { return s->active; }
int sprite3d_is_depth_sort_enabled(struct Sprite3D *s) { return s->depth_sort_enabled; }

struct Sprite3D *sprite3d_new()
{
    struct Sprite3D *s = (struct Sprite3D *)malloc(sizeof(struct Sprite3D));
    if (!s)
    {
        return 0;
    }
    sprite3d_init(s);
    return s;
}

void sprite3d_destroy(struct Sprite3D *s)
{
    if (!s)
    {
        return;
    }
    sprite3d_clear_triangles(s);
    free(s);
}
