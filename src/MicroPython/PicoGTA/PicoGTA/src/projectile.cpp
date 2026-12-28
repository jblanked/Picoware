#include "projectile.hpp"
#include "pico-game-engine/engine/sprite3d.hpp"
#include "general.hpp"
#include "game.hpp"
#include "pedestrian.hpp"
#include "vehicle.hpp"

PicoGTAProjectile::PicoGTAProjectile(PicoGTAWeapon *weapon, PicoGTA *city,
                                     float speed, float damage)
    : Entity("bullet", ENTITY_ICON, Vector(0.0f, 0.0f, 0.0f),
             Vector(0.2f, 0.2f, 0.2f), nullptr),
      city(city)
{
    (void)weapon;
    this->speed = speed;
    this->strength = damage;
    sprite_3d_type = SPRITE_3D_CUSTOM;
    if (!sprite_3d)
        sprite_3d = ENGINE_MEM_NEW Sprite3D();
    if (!sprite_3d->fromPath(ASSETS_FOLDER "bullet.sprite3d"))
        sprite_3d->createCube(0.0f, 0.0f, 0.0f, 0.2f, 0.2f, 0.2f, 0xFFFF);
}

PicoGTAProjectile::~PicoGTAProjectile()
{
    // nothing to do...
}

void PicoGTAProjectile::setMotion(bool motion)
{
    inMotion = motion;
    if (inMotion)
        is_visible = true;
}

void PicoGTAProjectile::deactivate()
{
    inMotion = false;
    is_visible = false;
    position_set(-100, -100);
    updateAABB();
}

void PicoGTAProjectile::render(Draw *draw, Game *game)
{
    (void)draw;
    (void)game;
}

void PicoGTAProjectile::collision(Entity *other, Game *game)
{
    if (!inMotion)
        return;
    switch (other->type)
    {
    case ENTITY_PLAYER:
    case ENTITY_NPC:
    case ENTITY_ICON:
        // projectiles should not collide with the player who fired them, so ignore
        // projectiles should not collide with weapons
        // projectiles should not collide with other projectiles
        return;
    case ENTITY_ENEMY:
    {
        // The player's own car and other players' cars cannot be destroyed.
        if (!city || !city->canBeKilled(other))
            break;
        other->health -= this->strength;
        other->move_timer = SPEED_SCALE(20.0f); // add a short move cooldown to enemies hit by projectiles
        other->elapsed_move_timer = 0;          // reset move timer to start cooldown immediately

        const bool otherHasDied = other->health <= 0;
        if (otherHasDied)
        {
            other->health = 0;
            other->state = ENTITY_DEAD;
        }

        PicoGTAPlayer *player = city->getPlayer();
        if (player)
            player->increaseXP(other->strength); // increase player XP by the enemy's strength

        if (otherHasDied)
        {
            // Traffic and pedestrians are pooled: the city keeps pointers to
            // them, so reuse the entity instead of letting the level delete it.
            city->respawnKilled(other);
        }
        break;
    }
    default:
        break;
    };
    // deactivate projectile and show hit flash
    this->hitPosition = this->position; // save before moving off-screen
    this->position_set(-100, -100);
    updateAABB();
    this->inMotion = false;
    this->hitTimer = 10;
    this->is_visible = false;
}

void PicoGTAProjectile::update(Game *game)
{
    if (!inMotion || !is_active || !game)
        return;
    const float fromX = position.x, fromZ = position.y;
    position.x += direction.x * speed;
    position.y += direction.y * speed;
    if (position.x < -PicoGTALandscape::WORLD_HALF ||
        position.x > PicoGTALandscape::WORLD_HALF ||
        position.y < -PicoGTALandscape::WORLD_HALF ||
        position.y > PicoGTALandscape::WORLD_HALF)
    {
        deactivate();
        return;
    }
    if (city && city->landscape.blocked(position.x, position.y, false, fromX, fromZ))
    {
        deactivate();
        return;
    }
    if (city && city->landscape.groundHeightAt(position.x, position.y) >= position.z)
    {
        deactivate();
        return;
    }
    const float dx = position.x - start_position.x, dy = position.y - start_position.y;
    if (dx * dx + dy * dy >= (float)FIELD_OF_VIEW_SQUARED)
    {
        deactivate();
        return;
    }
    if (sprite_3d)
        update3DSpritePosition();
    updateAABB();
}
