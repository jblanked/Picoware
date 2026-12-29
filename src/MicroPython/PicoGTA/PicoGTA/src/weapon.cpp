#include "weapon.hpp"
#include "pico-game-engine/engine/sprite3d.hpp"
#include "general.hpp"
#include "projectile.hpp"
#include <cstring>
#include <cmath>

// PicoGTA weapon
PicoGTAWeapon::PicoGTAWeapon(PicoGTAWeaponType type, const char *name,
                             Vector position, int variant)
    : Entity(name, ENTITY_NPC, position, Vector(1.0f, 1.0f, 1.0f),
             nullptr),
      weaponType(type), variant(variant), held(false),
      touched(false), ammo(0), maxAmmo(0), damage(0.0f)
{
    sprite_3d_type = SPRITE_3D_CUSTOM;
    switch (type)
    {
    case PICO_GTA_WEAPON_PISTOL:
        maxAmmo = 12;
        damage = 1.0f;
        break;
    case PICO_GTA_WEAPON_SUBMACHINE_GUN:
        maxAmmo = 30;
        damage = 1.0f;
        break;
    case PICO_GTA_WEAPON_ASSAULT_RIFLE:
        maxAmmo = 30;
        damage = 3.0f;
        break;
    default:
        maxAmmo = 0;
        damage = 0.0f;
        break;
    }
    ammo = maxAmmo;
    this->position = position;
    direction.x = 1.0f;
    direction.y = 0.0f;
    direction.z = 0.0f;
    loadSprite();
}

PicoGTAWeapon::~PicoGTAWeapon()
{
    // Level owns the projectile.
    currentProjectile = nullptr;
}

float PicoGTAWeapon::getProjectileSpeed() const
{
    switch (weaponType)
    {
    case PICO_GTA_WEAPON_PISTOL:
        return SPEED_SCALE(0.8f);
    case PICO_GTA_WEAPON_SUBMACHINE_GUN:
        return SPEED_SCALE(1.5f);
    case PICO_GTA_WEAPON_ASSAULT_RIFLE:
        return SPEED_SCALE(1.2f);
    default:
        return SPEED_SCALE(1.0f);
    }
}

float PicoGTAWeapon::spinRotation(float directionX, float directionZ) const
{
    return atan2f(directionX, -directionZ);
}

void PicoGTAWeapon::setHeld(bool held)
{
    this->held = held;
    if (held)
        touched = true;
}

void PicoGTAWeapon::addAmmo(uint16_t amount)
{
    ammo = ammo + amount > maxAmmo ? maxAmmo : (uint16_t)(ammo + amount);
}

void PicoGTAWeapon::addMaxAmmo(uint16_t amount)
{
    maxAmmo += amount;
}

void PicoGTAWeapon::reset()
{
    ammo = maxAmmo;
    held = false;
    touched = false;
    if (currentProjectile)
    {
        currentProjectile->is_active = false;
        currentProjectile = nullptr;
    }
}

bool PicoGTAWeapon::fire(Level *level, PicoGTA *city)
{
    if (!canFire() || !level)
        return false;
    if (currentProjectile && currentProjectile->isActive())
    {
        return false;
    }
    if (!currentProjectile)
    {
        currentProjectile = ENGINE_MEM_NEW PicoGTAProjectile(this, city, getProjectileSpeed(),
                                                             damage);
        if (!currentProjectile)
            return false;
        level->entity_add(currentProjectile);
    }
    currentProjectile->position_set(position);
    currentProjectile->start_position = currentProjectile->position;
    currentProjectile->direction = direction;
    currentProjectile->setMotion(true);
    if (currentProjectile->has3DSprite())
    {
        // Orient the bullet mesh along the firing direction, as in Ghouls.
        currentProjectile->set3DSpriteRotation(sprite_rotation);
        currentProjectile->update3DSpritePosition();
        currentProjectile->updateAABB();
    }
    ammo--;
    // Play the shot sound.
    const char *soundPath = nullptr;
    switch (weaponType)
    {
    case PICO_GTA_WEAPON_PISTOL:
        soundPath = ASSETS_FOLDER "pistol.wav";
        break;
    case PICO_GTA_WEAPON_SUBMACHINE_GUN:
        soundPath = ASSETS_FOLDER "sub-machine-gun.wav";
        break;
    case PICO_GTA_WEAPON_ASSAULT_RIFLE:
        soundPath = ASSETS_FOLDER "rifle.wav";
        break;
    default:
        break;
    }
    if (soundPath)
    {
        Game *game = level->getGame();
        if (game && game->getSound())
            game->getSound()->playWAV(soundPath);
    }
    return true;
}

bool PicoGTAWeapon::loadSprite()
{
    char path[128];
    const char *meshName = nullptr;
    switch (weaponType)
    {
    case PICO_GTA_WEAPON_PISTOL:
        meshName = "weapon-pistol";
        break;
    case PICO_GTA_WEAPON_SUBMACHINE_GUN:
        meshName = "weapon-submachine-gun";
        break;
    case PICO_GTA_WEAPON_ASSAULT_RIFLE:
        meshName = "weapon-assault-rifle";
        break;
    default:
        meshName = "weapon-pistol";
        break;
    }
    if (!sprite_3d)
        sprite_3d = ENGINE_MEM_NEW Sprite3D();
    snprintf(path, sizeof(path), "%s%s.sprite3d", ASSETS_FOLDER, meshName);
    if (!sprite_3d->fromPath(path))
        return false;
    sprite_3d->setDepthSortEnabled(true);
    snprintf(path, sizeof(path), "%s%s-%d.uv", ASSETS_FOLDER, meshName, variant);
    if (!sprite_3d->fromUVPath(path))
        return false;
    snprintf(path, sizeof(path), "%s%s-%d.rgb565", ASSETS_FOLDER, meshName, variant);
    if (!sprite_3d->fromTexturePath(path, 64, 64))
        return false;
    return true;
}

void PicoGTAWeapon::render(Draw *draw, Game *game)
{
    (void)draw;
    (void)game;
}

void PicoGTAWeapon::collision(Entity *other, Game *game)
{
    (void)other;
    (void)game;
}

void PicoGTAWeapon::update(Game *game)
{
    (void)game;
    if (!held)
    {
        // Rotate the facing direction in place so the mesh spins continuously.
        const float rotSpeed = SPEED_SCALE(0.2f);
        const float oldX = direction.x;
        direction.x = direction.x * cosf(-rotSpeed) - direction.y * sinf(-rotSpeed);
        direction.y = oldX * sinf(-rotSpeed) + direction.y * cosf(-rotSpeed);
        direction.z = 0.0f;
        set3DSpriteRotation(spinRotation(direction.x, direction.y));
    }
    if (sprite_3d)
        update3DSpritePosition();
    updateAABB();
}
