#include "game.hpp"

#ifdef ENGINE_LOG_INCLUDE
#include ENGINE_LOG_INCLUDE
#endif

Game::Game(
    const char *name,
    Vector size,
    Draw *draw,
    uint16_t fg_color,
    uint16_t bg_color,
    Camera *cameraContext,
    CallbackVoid start,
    CallbackVoid stop,
    CallbackVoid update)
    : name(name),
      levels{nullptr},
      current_level(nullptr),
      input(-1),
      pos(0, 0),
      old_pos(0, 0),
      size(size),
      is_active(false),
      bg_color(bg_color),
      fg_color(fg_color),
      should_stop(false),
      _start(start),
      _stop(stop),
      _update(update),
      camera(cameraContext == nullptr ? ENGINE_MEM_NEW Camera() : cameraContext),
      draw(draw),
      sound(ENGINE_MEM_NEW Sound())
{
    for (int i = 0; i < MAX_LEVELS; i++)
    {
        levels[i] = nullptr;
    }
    this->draw = draw;
    if (this->draw)
        this->draw->setFont();
}

Game::~Game()
{
    for (int i = 0; i < MAX_LEVELS; i++)
    {
        if (levels[i] != nullptr)
        {
            ENGINE_MEM_DELETE levels[i];
            levels[i] = nullptr;
        }
    }
    if (camera != nullptr)
    {
        ENGINE_MEM_DELETE camera;
        camera = nullptr;
    }
    draw = nullptr;
    if (sound != nullptr)
    {
        ENGINE_MEM_DELETE sound;
        sound = nullptr;
    }
}

void Game::clamp(float &value, float min, float max)
{
    if (value < min)
        value = min;
    if (value > max)
        value = max;
}

void Game::level_add(Level *level)
{
    for (int i = 0; i < MAX_LEVELS; i++)
    {
        if (this->levels[i] == nullptr)
        {
            this->levels[i] = level;
            return;
        }
    }
}

void Game::level_remove(Level *level)
{
    for (int i = 0; i < MAX_LEVELS; i++)
    {
        if (this->levels[i] == level)
        {
            this->levels[i] = nullptr;
            ENGINE_MEM_DELETE level;
            return;
        }
    }
}

void Game::level_switch(const char *name)
{
    for (int i = 0; i < MAX_LEVELS; i++)
    {
        if (this->levels[i] && strcmp(this->levels[i]->name, name) == 0)
        {
            // Stop the current level before switching
            if (this->current_level != nullptr)
            {
                this->current_level->stop();
            }

            this->current_level = this->levels[i];
            this->current_level->start();
            return;
        }
    }
}

void Game::level_switch(int index)
{
    if (index < MAX_LEVELS && this->levels[index] != nullptr)
    {
        // Stop the current level before switching
        if (this->current_level != nullptr)
        {
            this->current_level->stop();
        }

        this->current_level = this->levels[index];
        this->current_level->start();
    }
}

void Game::render(bool clamp)
{
    if (this->current_level == nullptr || this->should_stop)
    {
        return;
    }

    // render the level with the configured perspective
    this->current_level->render(this, clamp);
}

void Game::setCamera(const Camera &cameraContext)
{
    this->camera->position.x = cameraContext.position.x;
    this->camera->position.y = cameraContext.position.y;
    this->camera->position.z = cameraContext.position.z;
    this->camera->direction.x = cameraContext.direction.x;
    this->camera->direction.y = cameraContext.direction.y;
    this->camera->direction.z = cameraContext.direction.z;
    this->camera->plane.x = cameraContext.plane.x;
    this->camera->plane.y = cameraContext.plane.y;
    this->camera->plane.z = cameraContext.plane.z;
    this->camera->height = cameraContext.height;
    this->camera->perspective = cameraContext.perspective;
}

void Game::start()
{
    if (this->levels[0] == nullptr)
    {
        ENGINE_LOG_INFO("Game::start called but no levels are defined\n");
        return;
    }
    this->current_level = this->levels[0];

    // Call the game’s start callback (if any)
    if (this->_start)
    {
        this->_start();
    }

    // Start the level
    this->current_level->start();

    // Mark the game as active
    this->is_active = true;
}

void Game::stop()
{
    if (!this->is_active)
    {
        ENGINE_LOG_INFO("Game::stop called but game is not active\n");
        return;
    }

    if (this->_stop)
        this->_stop();

    if (this->current_level != nullptr)
        this->current_level->stop();

    this->is_active = false;

    // Clear all levels.
    for (int i = 0; i < MAX_LEVELS; i++)
    {
        ENGINE_MEM_DELETE this->levels[i];
        this->levels[i] = nullptr;
    }

    this->current_level = nullptr;

    // Clear the screen.
    if (this->draw)
        this->draw->fillScreen(bg_color);
}

void Game::update()
{
    if (!this->is_active || this->current_level == nullptr)
    {
        ENGINE_LOG_INFO("Game::update called but game is not active or current level is null\n");
        return;
    }

    if (this->should_stop)
    {
        return;
    }

    if (sound)
        sound->tick();

    if (this->_update)
        this->_update();

    // Update the level
    this->current_level->update(this);
}