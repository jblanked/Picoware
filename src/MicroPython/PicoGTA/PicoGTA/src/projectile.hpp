#pragma once
#include "pico-game-engine/engine/entity.hpp"
#include "pico-game-engine/engine/game.hpp"
#include "pico-game-engine/engine/level.hpp"

class PicoGTA;
class PicoGTAWeapon;

class PicoGTAProjectile : public Entity
{
public:
    PicoGTAProjectile(PicoGTAWeapon *weapon, PicoGTA *city, float speed,
                      float damage);
    ~PicoGTAProjectile() override;

    bool isActive() const { return inMotion; }
    float getSpeed() const { return speed; }
    float getDamage() const { return strength; }
    void setMotion(bool motion);
    void deactivate();
    void render(Draw *draw, Game *game) override;
    void collision(Entity *other, Game *game) override;
    void update(Game *game) override;

private:
    PicoGTA *city;
    bool inMotion = false;
    Vector hitPosition;
    uint8_t hitTimer;
};
