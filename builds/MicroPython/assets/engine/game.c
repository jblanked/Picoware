#define GAME_INITIAL_LEVELS 4

int game_init(struct Game *g, char *name, struct Vector *size, int fg_color, int bg_color)
{
    g->name = name;
    g->size.x = size->x;
    g->size.y = size->y;
    g->size.z = size->z;
    g->size.integer = size->integer;
    g->levels = (struct Level **)malloc(GAME_INITIAL_LEVELS * sizeof(struct Level *));
    g->level_capacity = g->levels ? GAME_INITIAL_LEVELS : 0;
    int i = 0;
    while (i < g->level_capacity)
    {
        g->levels[i] = 0;
        i++;
    }
    g->current_level = 0;
    g->input = -1;
    g->pos.x = 0.0;
    g->pos.y = 0.0;
    g->pos.z = 0.0;
    g->pos.integer = 0;
    g->old_pos.x = 0.0;
    g->old_pos.y = 0.0;
    g->old_pos.z = 0.0;
    g->old_pos.integer = 0;
    g->is_active = 0;
    g->bg_color = bg_color;
    g->fg_color = fg_color;
    g->should_stop = 0;
    camera_init(&g->camera);
    return 0;
}

int game_clamp(float *value, float minimum, float maximum)
{
    if (*value < minimum)
    {
        *value = minimum;
    }
    if (*value > maximum)
    {
        *value = maximum;
    }
    return 0;
}

int game_grow_levels(struct Game *g)
{
    int new_capacity = g->level_capacity ? g->level_capacity : GAME_INITIAL_LEVELS;
    new_capacity *= 2;
    struct Level **next = (struct Level **)malloc(new_capacity * sizeof(struct Level *));
    if (!next)
    {
        return 0;
    }
    int i = 0;
    while (i < new_capacity)
    {
        next[i] = 0;
        i++;
    }
    if (g->levels)
    {
        int used = 0;
        while (used < g->level_capacity)
        {
            next[used] = g->levels[used];
            used++;
        }
        free(g->levels);
    }
    g->levels = next;
    g->level_capacity = new_capacity;
    return 1;
}

int game_level_add(struct Game *g, struct Level *level)
{
    int i = 0;
    while (i < g->level_capacity)
    {
        if (!g->levels[i])
        {
            g->levels[i] = level;
            return 1;
        }
        i++;
    }
    if (!game_grow_levels(g))
    {
        return 0;
    }
    g->levels[g->level_capacity - 1] = level;
    return 1;
}

int game_level_remove(struct Game *g, struct Level *level)
{
    int i = 0;
    while (i < g->level_capacity)
    {
        if (g->levels[i] == level)
        {
            g->levels[i] = 0;
            return 1;
        }
        i++;
    }
    return 0;
}

int game_level_switch_name(struct Game *g, char *name)
{
    int i = 0;
    while (i < g->level_capacity)
    {
        if (g->levels[i] && strcmp(g->levels[i]->name, name) == 0)
        {
            if (g->current_level)
            {
                level_stop(g->current_level);
            }
            g->current_level = g->levels[i];
            level_start(g->current_level);
            return 1;
        }
        i++;
    }
    return 0;
}

int game_level_switch_index(struct Game *g, int index)
{
    if (index < g->level_capacity && g->levels[index])
    {
        if (g->current_level)
        {
            level_stop(g->current_level);
        }
        g->current_level = g->levels[index];
        level_start(g->current_level);
        return 1;
    }
    return 0;
}

int game_level_exists(struct Game *g, char *name)
{
    int i = 0;
    while (i < g->level_capacity)
    {
        if (g->levels[i] && strcmp(g->levels[i]->name, name) == 0)
        {
            return 1;
        }
        i++;
    }
    return 0;
}

int game_render(struct Game *g, int clamp)
{
    if (!g->current_level || g->should_stop)
    {
        return 0;
    }
    return level_render(g->current_level, g, clamp);
}

int game_set_camera(struct Game *g, struct Camera *camera)
{
    g->camera.position.x = camera->position.x;
    g->camera.position.y = camera->position.y;
    g->camera.position.z = camera->position.z;
    g->camera.position.integer = camera->position.integer;
    g->camera.direction.x = camera->direction.x;
    g->camera.direction.y = camera->direction.y;
    g->camera.direction.z = camera->direction.z;
    g->camera.direction.integer = camera->direction.integer;
    g->camera.plane.x = camera->plane.x;
    g->camera.plane.y = camera->plane.y;
    g->camera.plane.z = camera->plane.z;
    g->camera.plane.integer = camera->plane.integer;
    g->camera.height = camera->height;
    g->camera.distance = camera->distance;
    g->camera.perspective = camera->perspective;
    return 0;
}

int game_get_camera(struct Game *g, struct Camera *out)
{
    out->position.x = g->camera.position.x;
    out->position.y = g->camera.position.y;
    out->position.z = g->camera.position.z;
    out->position.integer = g->camera.position.integer;
    out->direction.x = g->camera.direction.x;
    out->direction.y = g->camera.direction.y;
    out->direction.z = g->camera.direction.z;
    out->direction.integer = g->camera.direction.integer;
    out->plane.x = g->camera.plane.x;
    out->plane.y = g->camera.plane.y;
    out->plane.z = g->camera.plane.z;
    out->plane.integer = g->camera.plane.integer;
    out->height = g->camera.height;
    out->distance = g->camera.distance;
    out->perspective = g->camera.perspective;
    return 0;
}

int game_start(struct Game *g)
{
    if (!g->levels || !g->levels[0])
    {
        return 0;
    }
    g->current_level = g->levels[0];
    level_start(g->current_level);
    g->is_active = 1;
    return 1;
}

int game_stop(struct Game *g)
{
    if (!g->is_active)
    {
        return 0;
    }
    if (g->current_level)
    {
        level_stop(g->current_level);
    }
    g->is_active = 0;
    int i = 0;
    while (i < g->level_capacity)
    {
        g->levels[i] = 0;
        i++;
    }
    g->current_level = 0;
    lcd_fill(g->bg_color);
    return 0;
}

struct Game *game_new(char *name, struct Vector *size, int fg_color, int bg_color)
{
    struct Game *g = (struct Game *)malloc(sizeof(struct Game));
    if (!g)
    {
        return 0;
    }
    game_init(g, name, size, fg_color, bg_color);
    return g;
}

int game_free(struct Game *g)
{
    if (!g)
    {
        return 0;
    }
    if (g->levels)
    {
        free(g->levels);
        g->levels = 0;
        g->level_capacity = 0;
    }
    free(g);
    return 0;
}

int game_update(struct Game *g)
{
    if (!g->is_active || !g->current_level || g->should_stop)
    {
        return 0;
    }
    return level_update(g->current_level, g);
}

int game_set_name(struct Game *g, char *name)
{
    g->name = name;
    return 0;
}
int game_set_position(struct Game *g, struct Vector *pos)
{
    g->pos.x = pos->x;
    g->pos.y = pos->y;
    g->pos.z = pos->z;
    g->pos.integer = pos->integer;
    return 0;
}
int game_set_size(struct Game *g, struct Vector *size)
{
    g->size.x = size->x;
    g->size.y = size->y;
    g->size.z = size->z;
    g->size.integer = size->integer;
    return 0;
}
int game_set_is_active(struct Game *g, int value)
{
    g->is_active = value;
    return 0;
}
int game_set_should_stop(struct Game *g, int value)
{
    g->should_stop = value;
    return 0;
}
int game_set_fg_color(struct Game *g, int color)
{
    g->fg_color = color;
    return 0;
}
int game_set_bg_color(struct Game *g, int color)
{
    g->bg_color = color;
    return 0;
}
int game_set_current_level(struct Game *g, struct Level *level)
{
    g->current_level = level;
    return 0;
}
int game_get_current_level(struct Game *g, struct Level **out)
{
    *out = g->current_level;
    return 1;
}
int game_get_input(struct Game *g) { return g->input; }
