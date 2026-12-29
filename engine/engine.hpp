#pragma once
#include "game.hpp"
#include ENGINE_DELAY_INCLUDE
#ifdef ENGINE_INPUT_INCLUDE
#include ENGINE_INPUT_INCLUDE
#endif
class GameEngine
{
private:
    bool clamp; // Whether to clamp the rendering.
    float fps;  // The frames per second of the game engine.
    Game *game; // The game to run.

public:
    GameEngine(Game *game, float fps, bool clamp = false)
        : clamp(clamp), fps(fps), game(game)
    {
    }

    ~GameEngine()
    {
        stop();
    }

    inline void run()
    {
        // Initialize the game if not already active.
        if (game && !game->is_active)
        {
            game->start();
        }

        while (game && game->is_active)
        {
            // Update the game
            game->update();

            // Render the game
            game->render(clamp);

            ENGINE_DELAY_MS(1000 / fps);
        }

        this->stop();
    }

    inline void runAsync(bool shouldDelay = false, bool shouldRender = true)
    {
        // Initialize the game if not already active.
        if (game && !game->is_active)
        {
            game->start();
        }

#ifdef ENGINE_INPUT_READ
        updateGameInput(ENGINE_INPUT_READ());
#endif

        // Update the game
        if (game)
        {
            game->update();
        }

        if (game && game->should_stop)
        {
            stop();
            return;
        }

        if (shouldRender)
        {
            render();
        }

        if (shouldDelay)
        {
            // Delay to control the frame rate
            ENGINE_DELAY_MS(1000 / fps);
        }
    }

    inline void setClamp(bool clamp)
    {
        this->clamp = clamp;
    }

    inline void render()
    {
        if (game)
        {
            game->render(clamp);
        }
    }

    inline void stop()
    {
        if (!game)
            return;

        // Stop the game
        game->stop();

        // clear the screen
        game->getDraw()->fillScreen(game->bg_color);

        ENGINE_MEM_DELETE game;
        game = nullptr;
    }

    inline void updateGameInput(int input)
    {
        if (game && game->is_active)
        {
            game->input = input;
        }
    }

    inline Game *getGame() const { return game; }
};
