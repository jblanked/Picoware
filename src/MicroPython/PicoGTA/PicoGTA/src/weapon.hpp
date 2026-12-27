#pragma once
#include "pico-game-engine/engine/entity.hpp"
#include "pico-game-engine/engine/game.hpp"
#include "pico-game-engine/engine/level.hpp"

class PicoGTA;
class PicoGTAProjectile;

enum PicoGTAWeaponType
{
    PICO_GTA_WEAPON_PISTOL,
    PICO_GTA_WEAPON_SUBMACHINE_GUN,
    PICO_GTA_WEAPON_ASSAULT_RIFLE,
    PICO_GTA_WEAPON_TYPE_COUNT
};

enum
{
    PICO_GTA_WEAPON_VARIANT_COUNT = 3
};

class PicoGTAWeapon : public Entity
{
public:
    PicoGTAWeapon(PicoGTAWeaponType type, const char *name, Vector position,
                  int variant = 0);
    ~PicoGTAWeapon() override;

    const char *getName() const { return name; }
    int getVariant() const { return variant; }
    PicoGTAWeaponType getWeaponType() const { return weaponType; }
    bool isHeld() const { return held; }
    bool isTouched() const { return touched; }
    bool canFire() const { return ammo > 0; }
    uint16_t getAmmo() const { return ammo; }
    uint16_t getMaxAmmo() const { return maxAmmo; }
    float getDamage() const { return damage; }
    float getProjectileSpeed() const;
    void setHeld(bool held);
    void addAmmo(uint16_t amount);
    void addMaxAmmo(uint16_t amount);
    void reset();
    bool fire(Level *level, PicoGTA *city);
    void render(Draw *draw, Game *game) override;
    void collision(Entity *other, Game *game) override;
    void update(Game *game) override;

private:
    bool loadSprite();
    float spinRotation(float directionX, float directionZ) const;

    PicoGTAWeaponType weaponType;
    int variant;
    bool held;
    bool touched;
    uint16_t ammo;
    uint16_t maxAmmo;
    float damage;
    PicoGTAProjectile *currentProjectile = nullptr;
};
