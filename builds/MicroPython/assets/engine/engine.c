struct GameEngine
{
    struct Game *game;
    float fps;
    int clamp;
};

int engine_init(struct GameEngine *engine, struct Game *game, float fps, int clamp)
{
    engine->game = game;
    engine->fps = fps;
    engine->clamp = clamp;
    return 0;
}

int engine_run(struct GameEngine *engine)
{
    if (engine->game && !engine->game->is_active)
    {
        game_start(engine->game);
    }
    while (engine->game && engine->game->is_active)
    {
        game_update(engine->game);
        game_render(engine->game, engine->clamp);
        delay_ms((int)(1000.0 / engine->fps));
    }
    return engine_stop(engine);
}

int engine_run_async(struct GameEngine *engine, int input, int should_delay, int should_render)
{
    if (engine->game && !engine->game->is_active)
    {
        game_start(engine->game);
    }
    engine_update_input(engine, input);
    if (engine->game)
    {
        game_update(engine->game);
    }
    if (engine->game && engine->game->should_stop)
    {
        return engine_stop(engine);
    }
    if (should_render)
    {
        engine_render(engine);
    }
    if (should_delay)
    {
        delay_ms((int)(1000.0 / engine->fps));
    }
    return 0;
}

int engine_render(struct GameEngine *engine)
{
    if (engine->game)
    {
        return game_render(engine->game, engine->clamp);
    }
    return 0;
}

int engine_stop(struct GameEngine *engine)
{
    if (!engine->game)
    {
        return 0;
    }
    game_stop(engine->game);
    engine->game = 0;
    return 0;
}

int engine_set_clamp(struct GameEngine *engine, int clamp_value)
{
    engine->clamp = clamp_value;
    return 0;
}

int engine_update_input(struct GameEngine *engine, int input)
{
    if (engine->game && engine->game->is_active)
    {
        engine->game->input = input;
    }
    return 0;
}

int engine_get_game(struct GameEngine *engine, struct Game **out)
{
    *out = engine->game;
    return 1;
}

float engine_get_fps(struct GameEngine *engine) { return engine->fps; }
int engine_get_clamp(struct GameEngine *engine) { return engine->clamp; }

struct GameEngine *engine_new(struct Game *game, float fps, int clamp)
{
    struct GameEngine *engine = (struct GameEngine *)malloc(sizeof(struct GameEngine));
    if (!engine)
    {
        return 0;
    }
    engine_init(engine, game, fps, clamp);
    return engine;
}

void engine_free(struct GameEngine *engine)
{
    if (!engine)
    {
        return;
    }
    engine_stop(engine);
    free(engine);
}
