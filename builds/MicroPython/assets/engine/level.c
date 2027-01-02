#define LEVEL_INITIAL_ENTITIES 8
#define LEVEL_MAX_PROJECTION_VERTICES 8

struct Level
{
    char *name;
    struct Vector size;
    int clear_allowed;
    int shadow_color;
    struct Vector light_direction;
    struct Game *game;
    struct Entity **entities;
    int entity_capacity;
    int entity_count;
    struct Vector cam_last;
    int cam_last_valid;
};

struct Game
{
    char *name;
    struct Vector size;
    struct Level **levels;
    int level_capacity;
    struct Level *current_level;
    int input;
    struct Vector pos;
    struct Vector old_pos;
    int is_active;
    int bg_color;
    int fg_color;
    int should_stop;
    struct Camera camera;
};

int level_init(struct Level *l, char *name, struct Vector *size, struct Game *game)
{
    l->name = name;
    l->size.x = size->x;
    l->size.y = size->y;
    l->size.z = size->z;
    l->size.integer = size->integer;
    l->clear_allowed = 1;
    l->shadow_color = 0;
    l->light_direction.x = 0.577;
    l->light_direction.y = 0.577;
    l->light_direction.z = 0.577;
    l->light_direction.integer = 0;
    l->game = game;
    l->entities = (struct Entity **)malloc(LEVEL_INITIAL_ENTITIES * sizeof(struct Entity *));
    l->entity_capacity = l->entities ? LEVEL_INITIAL_ENTITIES : 0;
    l->entity_count = 0;
    l->cam_last.x = 0.0;
    l->cam_last.y = 0.0;
    l->cam_last.z = 0.0;
    l->cam_last.integer = 0;
    l->cam_last_valid = 0;
    return 0;
}

int level_grow_entities(struct Level *l, int needed)
{
    if (needed <= l->entity_capacity)
    {
        return 1;
    }
    int new_capacity = l->entity_capacity ? l->entity_capacity : LEVEL_INITIAL_ENTITIES;
    while (new_capacity < needed)
    {
        new_capacity *= 2;
    }
    struct Entity **next = (struct Entity **)malloc(new_capacity * sizeof(struct Entity *));
    if (!next)
    {
        return 0;
    }
    if (l->entities && l->entity_count > 0)
    {
        memcpy(next, l->entities, l->entity_count * sizeof(int));
    }
    if (l->entities)
    {
        free(l->entities);
    }
    l->entities = next;
    l->entity_capacity = new_capacity;
    return 1;
}

int level_clear(struct Level *l)
{
    int i = 0;
    while (i < l->entity_count)
    {
        if (l->entities[i])
        {
            entity_stop(l->entities[i]);
            l->entities[i] = 0;
        }
        i++;
    }
    l->entity_count = 0;
    if (l->entities)
    {
        free(l->entities);
        l->entities = 0;
        l->entity_capacity = 0;
    }
    l->cam_last_valid = 0;
    return 0;
}

int level_entity_add(struct Level *l, struct Entity *entity)
{
    if (!entity || !l->game || !level_grow_entities(l, l->entity_count + 1))
    {
        return 0;
    }
    l->entities[l->entity_count] = entity;
    l->entity_count++;
    l->cam_last_valid = 0;
    entity_start(entity);
    return 1;
}

int level_entity_remove(struct Level *l, struct Entity *entity)
{
    if (!entity || l->entity_count == 0)
    {
        return 0;
    }
    int remove_index = -1;
    int i = 0;
    while (i < l->entity_count)
    {
        if (l->entities[i] == entity)
        {
            remove_index = i;
            break;
        }
        i++;
    }
    if (remove_index == -1)
    {
        return 0;
    }
    entity_stop(l->entities[remove_index]);
    i = remove_index;
    while (i + 1 < l->entity_count)
    {
        l->entities[i] = l->entities[i + 1];
        i++;
    }
    l->entities[l->entity_count - 1] = 0;
    l->entity_count--;
    l->cam_last_valid = 0;
    return 1;
}

int level_get_entity(struct Level *l, int index, struct Entity **out)
{
    if (index < 0 || index >= l->entity_count)
    {
        return 0;
    }
    *out = l->entities[index];
    return 1;
}

int level_get_entity_count(struct Level *l) { return l->entity_count; }

int level_collision_list(struct Level *l, struct Entity *entity, struct Entity **out, int *count)
{
    *count = 0;
    if (l->entity_count == 0)
    {
        return 0;
    }
    int i = 0;
    while (i < l->entity_count)
    {
        if (l->entities[i] && l->entities[i] != entity && level_is_collision(l, entity, l->entities[i]))
        {
            out[*count] = l->entities[i];
            *count = *count + 1;
        }
        i++;
    }
    return 1;
}

int level_is_collision(struct Level *l, struct Entity *a, struct Entity *b)
{
    float ax0 = a->position.x;
    float ax1 = ax0 + a->size.x;
    float az0 = a->position.y;
    float az1 = az0 + (a->size.z > 0.0 ? a->size.z : a->size.y);
    if (entity_has_3d_sprite(a))
    {
        ax0 = a->aabb_min.x;
        ax1 = a->aabb_max.x;
        az0 = a->aabb_min.z;
        az1 = a->aabb_max.z;
    }
    float bx0 = b->position.x;
    float bx1 = bx0 + b->size.x;
    float bz0 = b->position.y;
    float bz1 = bz0 + (b->size.z > 0.0 ? b->size.z : b->size.y);
    if (entity_has_3d_sprite(b))
    {
        bx0 = b->aabb_min.x;
        bx1 = b->aabb_max.x;
        bz0 = b->aabb_min.z;
        bz1 = b->aabb_max.z;
    }
    if (ax0 < bx1 && ax1 > bx0 && az0 < bz1 && az1 > bz0)
    {
        return 1;
    }
    return 0;
}

int level_has_collided(struct Level *l, struct Entity *entity)
{
    int i = 0;
    while (i < l->entity_count)
    {
        if (l->entities[i] && l->entities[i] != entity && level_is_collision(l, entity, l->entities[i]))
        {
            return 1;
        }
        i++;
    }
    return 0;
}

int level_project3d_to_2d(struct Vector *vertex, struct Vector *player_pos, struct Vector *player_dir, float view_height, struct Vector *screen_size, struct Vector *result)
{
    float world_dx = vertex->x - player_pos->x;
    float world_dz = vertex->z - player_pos->y;
    float world_dy = vertex->y - view_height;
    float camera_x = world_dx * -player_dir->y + world_dz * player_dir->x;
    float camera_z = world_dx * player_dir->x + world_dz * player_dir->y;
    if (camera_z <= 0.1)
    {
        result->x = -1.0;
        result->y = -1.0;
        result->z = 0.0;
        result->integer = 0;
        return 0;
    }
    float inv_camera_z = 1.0 / camera_z;
    result->x = camera_x * inv_camera_z * screen_size->y + (screen_size->x * 0.5);
    result->y = -world_dy * inv_camera_z * screen_size->y + (screen_size->y * 0.5);
    result->z = camera_z;
    result->integer = 0;
    return 1;
}

float level_projection_bound(float value, float maximum)
{
    if (value < 0.0)
    {
        return 0.0;
    }
    if (value > maximum)
    {
        return maximum;
    }
    return value;
}

float level_projection_distance(struct Vector *vertex, struct Vector *normal, float offset)
{
    return normal->x * vertex->x + normal->y * vertex->y + normal->z * vertex->z + offset;
}

int level_projection_clip(struct Vector *input, int count, struct Vector *output, struct Vector *normal, float offset)
{
    int written = 0;
    struct Vector previous = input[count - 1];
    float previous_distance = level_projection_distance(&previous, normal, offset);
    int i = 0;
    while (i < count)
    {
        struct Vector current = input[i];
        float current_distance = level_projection_distance(&current, normal, offset);
        if ((current_distance > 0.0 && previous_distance < 0.0) || (current_distance < 0.0 && previous_distance > 0.0))
        {
            if (written == LEVEL_MAX_PROJECTION_VERTICES)
            {
                return 0;
            }
            float t = previous_distance / (previous_distance - current_distance);
            output[written].x = previous.x + t * (current.x - previous.x);
            output[written].y = previous.y + t * (current.y - previous.y);
            output[written].z = previous.z + t * (current.z - previous.z);
            output[written].integer = 0;
            written++;
        }
        if (current_distance >= 0.0)
        {
            if (written == LEVEL_MAX_PROJECTION_VERTICES)
            {
                return 0;
            }
            output[written].x = current.x;
            output[written].y = current.y;
            output[written].z = current.z;
            output[written].integer = current.integer;
            written++;
        }
        previous = current;
        previous_distance = current_distance;
        i++;
    }
    return written;
}

int level_projection_project(struct Vector *triangle, float width, float height, int clamp, struct Vector *output)
{
    int i = 0;
    while (i < 3)
    {
        output[i].x = triangle[i].x;
        output[i].y = triangle[i].y;
        output[i].z = triangle[i].z;
        output[i].integer = triangle[i].integer;
        i++;
    }
    struct Vector scratch[LEVEL_MAX_PROJECTION_VERTICES];
    struct Vector *input = output;
    struct Vector *target = scratch;
    float half_width = width * 0.5;
    float half_height = height * 0.5;
    int count = 3;
    int planes = 5;
    if (clamp)
    {
        planes = 1;
    }
    int plane = 0;
    while (plane < planes)
    {
        struct Vector normal;
        float offset = 0.0;
        if (plane == 0)
        {
            normal.x = 0.0;
            normal.y = 0.0;
            normal.z = 1.0;
            offset = -0.1;
        }
        else if (plane == 1)
        {
            normal.x = height;
            normal.y = 0.0;
            normal.z = half_width;
            offset = 0.0;
        }
        else if (plane == 2)
        {
            normal.x = -height;
            normal.y = 0.0;
            normal.z = width - 1.0 - half_width;
            offset = 0.0;
        }
        else if (plane == 3)
        {
            normal.x = 0.0;
            normal.y = -height;
            normal.z = half_height;
            offset = 0.0;
        }
        else
        {
            normal.x = 0.0;
            normal.y = height;
            normal.z = height - 1.0 - half_height;
            offset = 0.0;
        }
        int inside = 0;
        int j = 0;
        while (j < count)
        {
            if (level_projection_distance(&input[j], &normal, offset) >= 0.0)
            {
                inside++;
            }
            j++;
        }
        if (inside == count)
        {
            plane++;
            continue;
        }
        if (inside == 0)
        {
            return 0;
        }
        count = level_projection_clip(input, count, target, &normal, offset);
        if (count < 3)
        {
            return 0;
        }
        struct Vector *previous = input;
        input = target;
        target = previous;
        plane++;
    }
    i = 0;
    while (i < count)
    {
        float depth = input[i].z;
        if (depth < 0.1)
        {
            depth = 0.1;
        }
        float scale = height / depth;
        output[i].x = level_projection_bound(input[i].x * scale + half_width, width - 1.0);
        output[i].y = level_projection_bound(-input[i].y * scale + half_height, height - 1.0);
        output[i].z = input[i].z;
        output[i].integer = 0;
        i++;
    }
    return count;
}

int level_project_vertex(struct Vector *vertex, struct Vector *screen, struct Vector *out)
{
    float inverse_depth = 1.0 / vertex->z;
    float scale = screen->y * inverse_depth;
    out->x = vertex->x * scale + screen->x * 0.5;
    out->y = -vertex->y * scale + screen->y * 0.5;
    out->z = inverse_depth;
    out->integer = 0;
    return 0;
}

int level_draw_projected_triangle(struct Vector *vertices, struct Vector *screen, int color, int wireframe, int clamp, int alpha)
{
    struct Vector polygon[LEVEL_MAX_PROJECTION_VERTICES];
    int count = level_projection_project(vertices, screen->x, screen->y, clamp, polygon);
    if (count < 3)
    {
        return 0;
    }
    int fan = 1;
    while (fan + 1 < count)
    {
        if (alpha == 255)
        {
            lcd_fill_triangle((int)polygon[0].x, (int)polygon[0].y, (int)polygon[fan].x, (int)polygon[fan].y, (int)polygon[fan + 1].x, (int)polygon[fan + 1].y, color);
        }
        else
        {
            lcd_fill_triangle_alpha((int)polygon[0].x, (int)polygon[0].y, (int)polygon[fan].x, (int)polygon[fan].y, (int)polygon[fan + 1].x, (int)polygon[fan + 1].y, color, alpha);
        }
        if (wireframe)
        {
            int r = ((color >> 11) & 31) + ((31 - ((color >> 11) & 31)) >> 1);
            int g = ((color >> 5) & 63) + ((63 - ((color >> 5) & 63)) >> 1);
            int b = (color & 31) + ((31 - (color & 31)) >> 1);
            int outline = (r << 11) | (g << 5) | b;
            lcd_triangle((int)polygon[0].x, (int)polygon[0].y, (int)polygon[fan].x, (int)polygon[fan].y, (int)polygon[fan + 1].x, (int)polygon[fan + 1].y, outline);
        }
        fan++;
    }
    return 1;
}

int level_is_on_screen(struct Level *l, struct Entity *entity, struct Camera *cam, struct Vector *screen, struct Vector *game_pos)
{
    if (!entity || screen->x < 1 || screen->y < 1)
    {
        return 0;
    }
    if (!entity_has_3d_sprite(entity))
    {
        float sx0 = entity->aabb_min.x - game_pos->x;
        float sx1 = entity->aabb_max.x - game_pos->x;
        float sy0 = entity->aabb_min.y - game_pos->y;
        float sy1 = entity->aabb_max.y - game_pos->y;
        if (sx1 < 0.0 || sy1 < 0.0 || sx0 >= screen->x || sy0 >= screen->y)
        {
            return 0;
        }
        return 1;
    }
    float half_width = screen->x * 0.5;
    float half_height = screen->y * 0.5;
    int draw_shadow = l->shadow_color != 0 && l->light_direction.y > 0.01;
    float slx = 0.0;
    float slz = 0.0;
    if (draw_shadow)
    {
        slx = l->light_direction.x / l->light_direction.y;
        slz = l->light_direction.z / l->light_direction.y;
    }
    float sx0 = screen->x;
    float sx1 = -1.0;
    float sy0 = screen->y;
    float sy1 = -1.0;
    int has_front_corner = 0;
    int crosses_near_plane = 0;
    int corner_count = 8;
    if (draw_shadow)
    {
        corner_count = 16;
    }
    int i = 0;
    while (i < corner_count)
    {
        float world_x = entity->aabb_max.x;
        if ((i & 1) == 0)
        {
            world_x = entity->aabb_min.x;
        }
        float world_y = entity->aabb_max.y;
        if ((i & 2) == 0)
        {
            world_y = entity->aabb_min.y;
        }
        float world_z = entity->aabb_max.z;
        if ((i & 4) == 0)
        {
            world_z = entity->aabb_min.z;
        }
        int shadow = i >= 8;
        float x = world_x;
        float y = world_y;
        float z = world_z;
        if (shadow)
        {
            x = world_x - world_y * slx;
            y = 0.0;
            z = world_z - world_y * slz;
        }
        float dx = x - cam->position.x;
        float dz = z - cam->position.y;
        float camera_x = dx * -cam->direction.y + dz * cam->direction.x;
        float camera_y = y - cam->height;
        float camera_z = dx * cam->direction.x + dz * cam->direction.y;
        if (camera_z <= 0.1)
        {
            crosses_near_plane = 1;
            i++;
            continue;
        }
        has_front_corner = 1;
        float scale = screen->y / camera_z;
        float sx = camera_x * scale + half_width;
        float sy = -camera_y * scale + half_height;
        if (sx < sx0)
            sx0 = sx;
        if (sx > sx1)
            sx1 = sx;
        if (sy < sy0)
            sy0 = sy;
        if (sy > sy1)
            sy1 = sy;
        i++;
    }
    if (!has_front_corner)
    {
        return 0;
    }
    if (crosses_near_plane)
    {
        return 1;
    }
    if (sx1 < 0.0 || sy1 < 0.0 || sx0 >= screen->x || sy0 >= screen->y)
    {
        return 0;
    }
    return 1;
}

int level_project_billboard(struct Level *l, struct Camera *cam, struct Vector *epos, float world_height, int *out_x, int *out_y, int *out_w, int *out_h)
{
    float cam_a = -cam->direction.y;
    float cam_b = cam->direction.x;
    float wx = epos->x - cam->position.x;
    float wz = epos->y - cam->position.y;
    float camera_x = wx * cam_a + wz * cam_b;
    float camera_z = wx * cam->direction.x + wz * cam->direction.y;
    if (!(camera_z > 0.1 && camera_z <= 60.0))
    {
        return 0;
    }
    struct Vector screen;
    screen.x = (float)screen_width();
    screen.y = (float)screen_height();
    float scale = screen.y / camera_z;
    float sx = camera_x * scale + screen.x * 0.5;
    float feet = cam->height * scale + screen.y * 0.5;
    float top = -(world_height - cam->height) * scale + screen.y * 0.5;
    float h = feet - top;
    float w = world_height * scale;
    if (!(w >= 1.0 && h >= 1.0 && h <= 65535.0))
    {
        return 0;
    }
    if (w > screen.x)
    {
        w = screen.x;
    }
    float left = sx - w * 0.5;
    if (!(left > -w && left < screen.x && top > -h && top < screen.y))
    {
        return 0;
    }
    *out_x = (int)(left + (left < 0.0 ? -0.5 : 0.5));
    *out_y = (int)(top + (top < 0.0 ? -0.5 : 0.5));
    *out_w = (int)(w + 0.5);
    *out_h = (int)(h + 0.5);
    return 1;
}

int level_render_3d_sprite(struct Level *l, struct Sprite3D *sprite_3d, struct Vector *player_pos, struct Vector *player_dir, float view_height, int clamp, int draw_shadow)
{
    if (!sprite_3d)
    {
        return 0;
    }
    struct Vector screen;
    screen.x = (float)screen_width();
    screen.y = (float)screen_height();
    float cam_a = -player_dir->y;
    float cam_b = player_dir->x;
    float cam_c = player_dir->x;
    float cam_d = player_dir->y;
    int do_shadow = draw_shadow && l->shadow_color != 0 && l->light_direction.y > 0.01;
    float slx = 0.0;
    float slz = 0.0;
    if (do_shadow)
    {
        slx = l->light_direction.x / l->light_direction.y;
        slz = l->light_direction.z / l->light_direction.y;
    }
    int index = 0;
    struct Triangle3D triangle;
    struct Vector vertices[3];
    int j = 0;
    float xs = 0.0;
    float ys = 0.0;
    float zs = 0.0;
    while (index < sprite3d_get_count(sprite_3d))
    {
        if (!sprite3d_get_transformed_triangle(sprite_3d, index, player_pos, &triangle, view_height))
        {
            index++;
            continue;
        }
        if (do_shadow)
        {
            j = 0;
            while (j < 3)
            {
                if (j == 0)
                {
                    xs = triangle.x1;
                    ys = triangle.y1;
                    zs = triangle.z1;
                }
                else if (j == 1)
                {
                    xs = triangle.x2;
                    ys = triangle.y2;
                    zs = triangle.z2;
                }
                else
                {
                    xs = triangle.x3;
                    ys = triangle.y3;
                    zs = triangle.z3;
                }
                float sx = xs - player_pos->x - ys * slx;
                float sz = zs - player_pos->y - ys * slz;
                vertices[j].x = sx * cam_a + sz * cam_b;
                vertices[j].y = -view_height;
                vertices[j].z = sx * cam_c + sz * cam_d;
                vertices[j].integer = 0;
                j++;
            }
            level_draw_projected_triangle(vertices, &screen, l->shadow_color, 0, clamp, 128);
        }
        j = 0;
        while (j < 3)
        {
            if (j == 0)
            {
                xs = triangle.x1;
                ys = triangle.y1;
                zs = triangle.z1;
            }
            else if (j == 1)
            {
                xs = triangle.x2;
                ys = triangle.y2;
                zs = triangle.z2;
            }
            else
            {
                xs = triangle.x3;
                ys = triangle.y3;
                zs = triangle.z3;
            }
            float wx = xs - player_pos->x;
            float wz = zs - player_pos->y;
            vertices[j].x = wx * cam_a + wz * cam_b;
            vertices[j].y = ys - view_height;
            vertices[j].z = wx * cam_c + wz * cam_d;
            vertices[j].integer = 0;
            j++;
        }
        level_draw_projected_triangle(vertices, &screen, triangle.color, triangle.wireframe, clamp, 255);
        index++;
    }
    return 0;
}

int level_render(struct Level *l, struct Game *g, int clamp)
{
    if (!g)
    {
        return 0;
    }
    if (l->clear_allowed)
    {
        lcd_fill(g->bg_color);
    }
    struct Entity *player = 0;
    int i = 0;
    while (i < l->entity_count)
    {
        if (l->entities[i] && !player && l->entities[i]->is_player)
        {
            player = l->entities[i];
        }
        i++;
    }
    if (g->camera.perspective == CAMERA_THIRD_PERSON && player)
    {
        float dir_length = sqrtf(player->direction.x * player->direction.x + player->direction.y * player->direction.y);
        if (dir_length < 0.001)
        {
            dir_length = 1.0;
            player->direction.x = 1.0;
            player->direction.y = 0.0;
        }
        float normalized_dir_x = player->direction.x / dir_length;
        float normalized_dir_y = player->direction.y / dir_length;
        g->camera.position.x = player->position.x - normalized_dir_x * g->camera.distance;
        g->camera.position.y = player->position.y - normalized_dir_y * g->camera.distance;
        g->camera.direction.x = normalized_dir_x;
        g->camera.direction.y = normalized_dir_y;
        g->camera.plane.x = player->plane.x;
        g->camera.plane.y = player->plane.y;
    }
    if (l->entity_count == 0)
    {
        return 0;
    }
    struct Vector screen;
    screen.x = (float)screen_width();
    screen.y = (float)screen_height();
    int draw_shadow = l->shadow_color != 0 && l->light_direction.y > 0.01;
    struct Camera entity_camera;
    entity_camera.position.x = g->camera.position.x;
    entity_camera.position.y = g->camera.position.y;
    entity_camera.position.z = g->camera.position.z;
    entity_camera.position.integer = g->camera.position.integer;
    entity_camera.direction.x = g->camera.direction.x;
    entity_camera.direction.y = g->camera.direction.y;
    entity_camera.direction.z = g->camera.direction.z;
    entity_camera.direction.integer = g->camera.direction.integer;
    entity_camera.plane.x = g->camera.plane.x;
    entity_camera.plane.y = g->camera.plane.y;
    entity_camera.plane.z = g->camera.plane.z;
    entity_camera.plane.integer = g->camera.plane.integer;
    entity_camera.distance = g->camera.distance;
    entity_camera.height = g->camera.height;
    entity_camera.perspective = g->camera.perspective;
    if (g->camera.perspective == CAMERA_FIRST_PERSON && player)
    {
        entity_camera.position.x = player->position.x;
        entity_camera.position.y = player->position.y;
        entity_camera.position.z = player->position.z;
        entity_camera.direction.x = player->direction.x;
        entity_camera.direction.y = player->direction.y;
        entity_camera.direction.z = player->direction.z;
    }
    i = 0;
    while (i < l->entity_count)
    {
        struct Entity *ent = l->entities[i];
        if (ent && ent->is_active && ent->is_visible)
        {
            if (entity_has_3d_sprite(ent))
            {
                entity_update_3d_sprite_position(ent);
            }
            if (ent->aabb_dirty)
            {
                entity_update_aabb(ent);
            }
            if (!level_is_on_screen(l, ent, &entity_camera, &screen, &g->pos))
            {
                i++;
                continue;
            }
            struct Image *billboard_image = 0;
            if (billboard_view_for_facing(&ent->billboard, 0.0, ent->billboard_pose, &billboard_image))
            {
                if (billboard_image && image_has_data(billboard_image) && image_has_mask(billboard_image))
                {
                    int bx = 0;
                    int by = 0;
                    int bw = 0;
                    int bh = 0;
                    if (level_project_billboard(l, &entity_camera, &ent->position, ent->billboard_world_height, &bx, &by, &bw, &bh))
                    {
                        image_render_masked(billboard_image, bx, by, bw, bh);
                    }
                }
            }
            if (ent->sprite)
            {
                image_render(ent->sprite, (int)(ent->position.x - g->pos.x), (int)(ent->position.y - g->pos.y));
            }
            if (entity_has_3d_sprite(ent))
            {
                if (g->camera.perspective == CAMERA_FIRST_PERSON)
                {
                    if (ent->is_player)
                    {
                        level_render_3d_sprite(l, &ent->sprite_3d, &ent->position, &ent->direction, g->camera.height, clamp, draw_shadow);
                    }
                    else if (player)
                    {
                        level_render_3d_sprite(l, &ent->sprite_3d, &player->position, &player->direction, g->camera.height, clamp, draw_shadow);
                    }
                }
                else if (g->camera.perspective == CAMERA_THIRD_PERSON)
                {
                    level_render_3d_sprite(l, &ent->sprite_3d, &g->camera.position, &g->camera.direction, g->camera.height, clamp, draw_shadow);
                }
            }
        }
        i++;
    }
    if (l->clear_allowed)
    {
        lcd_swap();
    }
    return 0;
}

int level_start(struct Level *l) { return 0; }
int level_stop(struct Level *l) { return 0; }

int level_update(struct Level *l, struct Game *g)
{
    if (!g)
    {
        return 0;
    }
    int i = 0;
    while (i < l->entity_count)
    {
        struct Entity *ent = l->entities[i];
        if (ent)
        {
            entity_update(ent);
            int j = i + 1;
            while (j < l->entity_count)
            {
                struct Entity *other = l->entities[j];
                if (other && other->is_active && level_is_collision(l, ent, other))
                {
                    entity_collision(ent, other);
                    entity_collision(other, ent);
                }
                j++;
            }
        }
        i++;
    }
    return 0;
}

int level_set_clear_allowed(struct Level *l, int value)
{
    l->clear_allowed = value;
    return 0;
}
int level_is_clear_allowed(struct Level *l) { return l->clear_allowed; }
int level_set_shadow_color(struct Level *l, int color)
{
    l->shadow_color = color;
    return 0;
}
int level_get_shadow_color(struct Level *l) { return l->shadow_color; }
int level_set_game(struct Level *l, struct Game *game)
{
    l->game = game;
    return 0;
}
int level_get_game(struct Level *l, struct Game **out)
{
    *out = l->game;
    return 1;
}

int level_set_light_direction(struct Level *l, float x, float y, float z)
{
    float len = sqrtf(x * x + y * y + z * z);
    if (len > 0.0001)
    {
        l->light_direction.x = x / len;
        l->light_direction.y = y / len;
        l->light_direction.z = z / len;
    }
    return 0;
}

int level_get_light_direction(struct Level *l, struct Vector *out)
{
    out->x = l->light_direction.x;
    out->y = l->light_direction.y;
    out->z = l->light_direction.z;
    out->integer = l->light_direction.integer;
    return 0;
}

struct Level *level_new(char *name, struct Vector *size, struct Game *game)
{
    struct Level *l = (struct Level *)malloc(sizeof(struct Level));
    if (!l)
    {
        return 0;
    }
    level_init(l, name, size, game);
    return l;
}

int level_free(struct Level *l)
{
    if (!l)
    {
        return 0;
    }
    level_clear(l);
    free(l);
    return 0;
}
