#include "player.hpp"
#include "game.hpp"
#include "general.hpp"
#include "weapon.hpp"
#include <math.h>
#include <cinttypes>
#include HTTP_INCLUDE
#include JSON_INCLUDE

#ifdef ENGINE_STORAGE_INCLUDE
#include ENGINE_STORAGE_INCLUDE
#endif

#ifndef PICO_GTA_WALK_FRAMES
#define PICO_GTA_WALK_FRAMES 16
#endif

PicoGTAPlayer::PicoGTAPlayer(const char *user_name, const char *user_pass)
    : Entity("", ENTITY_PLAYER, Vector(3.35f, -10.0f), Vector(0.681f, 1.792f, 0.649f),
             nullptr, nullptr, nullptr, CallbackEntityGame(), CallbackEntityGame(),
             CallbackEntityGame(), CallbackEntityDrawGame(), CallbackEntityEntityGame(),
             false, SPRITE_3D_CUSTOM, 0xFD20)
{
    direction = Vector(0.0f, 1.0f);
    plane = Vector(-0.72f, 0.0f);
    level = 1;
    health = 100.0f;
    max_health = 100.0f;
    is_player = true;
    start_position = position;
    end_position = position;
    if (user_name)
        snprintf(username, sizeof(username), "%s", user_name);
    if (user_pass)
        snprintf(password, sizeof(password), "%s", user_pass);
    name = username;
    const char *sprite_path = ASSETS_FOLDER "/woman.sprite3d";
    sprite_3d = ENGINE_MEM_NEW Sprite3D();
    if (!sprite_3d || !sprite_3d->fromPath(sprite_path, false))
    {
        ENGINE_MEM_DELETE sprite_3d;
        sprite_3d = nullptr;
    }
    else
    {
        sprite_3d->setDepthSortEnabled(true);
        sprite_3d->fromUVPath(ASSETS_FOLDER "/woman-original.uv");
        sprite_3d->fromTexturePath(ASSETS_FOLDER "/woman-original.rgb565", 128, 64);
        // Leg rest pose for walk swing
        for (int block = 0; block < 8; block++)
        {
            const int src = (block < 6) ? 132 + block * 12 : 354 + (block - 6) * 12;
            for (int k = 0; k < 12; k++)
                sprite_3d->getTriangle(src + k, leg_base[block * 12 + k]);
        }
        for (int block = 0; block < 6; block++)
        {
            const int src = 60 + block * 12;
            for (int k = 0; k < 12; k++)
                sprite_3d->getTriangle(src + k, arm_base[block * 12 + k]);
        }
    }
    is_visible = true;
}

PicoGTAPlayer::~PicoGTAPlayer()
{
}

void PicoGTAPlayer::collision(Entity *other, Game *game)
{
    (void)game;
    if (!city || !other)
        return;

    switch (other->type)
    {
    case ENTITY_ENEMY: // pedestrian (take damage)
        // Check if enemy can attack
        if (other->elapsed_attack_timer >= other->attack_timer)
        {
            other->elapsed_attack_timer = 0; // Reset enemy attack timer
            this->health -= other->strength;
            this->state = ENTITY_ATTACKED;
            if (this->health <= 0)
            {
                this->health = 0;
                this->state = ENTITY_DEAD;
            }
        }
        break;
    case ENTITY_NPC: // weapons (pick up)
    {
        PicoGTAWeapon *weapon = static_cast<PicoGTAWeapon *>(other);
        if (!weapon)
        {
            ENGINE_LOG_INFO("[PicoGTAPlayer:collision] Failed to cast collided NPC to Weapon\n");
            return;
        }
        if (weapon->isHeld())
        {
            return; // already held
        }
        city->equipWeapon(weapon);
        Sound *sound = game->getSound();
        if (sound)
        {
            sound->playWAV(ASSETS_FOLDER "weapon-pickup.wav");
        }
        char alertMsg[64];
        snprintf(alertMsg, sizeof(alertMsg), "Picked up %s!", weapon->name);
        city->setMessage(alertMsg, 120);
        break;
    }
    case ENTITY_3D_SPRITE: // map walls, houses, trees, etc (collide with)
        break;
    case ENTITY_ICON: // projectiles
        // already handled in Projectile::collision, so we don't need to do anything here
        break;
    default:
        break;
    };
}

void PicoGTAPlayer::increaseXP(uint16_t amount)
{
    xp += amount;
    uint16_t old_level = (uint16_t)level;
    // Determine the player's level based on XP
    level = 1;
    uint32_t xp_required = 100; // Base XP for level 2

    while (level < 100 && xp >= xp_required) // Maximum level supported
    {
        level++;
        xp_required = (uint32_t)(xp_required * 1.5); // 1.5 growth factor per level
    }

    // Update strength and max health based on the new level
    strength = 10 + (level * 1);           // 1 strength per level
    max_health = 100 + ((level - 1) * 10); // 10 health per level

    if (level > old_level && city)
    {
        char levelUpMessage[32];
        snprintf(levelUpMessage, sizeof(levelUpMessage), "Leveled up to %d!", (uint16_t)level);
        city->setMessage(levelUpMessage, 120);
    }
}

void PicoGTAPlayer::render(Draw *canvas, Game *game)
{
    if (!canvas || !game || !game->current_level)
    {
        return;
    }
    if (city)
    {
        city->drawSupportingHill(*this, canvas, game);
        city->drawHud(canvas);
        // Hide the sprite for the rest of this frame's draw (weapon view),
        // while render() still runs. updateEquippedWeapon restores the
        // type before the next render.
        if (city->hasEquippedWeapon())
            sprite_3d_type = SPRITE_3D_NONE;
    }
}

void PicoGTAPlayer::update(Game *game)
{
    if (!game || !game->is_active || !game->current_level)
    {
        return;
    }
    if (city)
    {
        city->update();
        if (city->isActive())
            city->updatePlayer(this, game);
        city->resetInput();
    }
    // Walk swing rotates leg cubes around the hips
    if (!sprite_3d || !is_visible)
        was_moving = false;
    if (sprite_3d && is_visible)
    {
        const bool moving = hasChangedPosition();
        const bool onset = moving && !was_moving;
        was_moving = moving;
        bool walking = moving;
        float walk_weight = 1.0f;
        if (moving)
        {
            const float dx = position.x - old_position.x;
            const float dy = position.y - old_position.y;
            const float dist = sqrtf(dx * dx + dy * dy);
            walk_phase_step = dist * 0.5f;
            const float prev_phase = walk_phase;
            walk_phase += walk_phase_step;
            // Footstep on onset or phase crossing.
            if (onset || (int)(walk_phase / 3.14159f) != (int)(prev_phase / 3.14159f))
            {
                Sound *sound = game->getSound();
                if (sound)
                    sound->playWAV(dist >= 0.7f ? ASSETS_FOLDER "run.wav"
                                                : ASSETS_FOLDER "walk.wav");
            }
            walk_stop_frames = PICO_GTA_WALK_FRAMES;
            leg_dirty = true;
        }
        else if (walk_stop_frames > 0)
        {
            const int frames_left = walk_stop_frames;
            walk_phase += walk_phase_step;
            walk_stop_frames--;
            walk_weight = static_cast<float>(frames_left - 1) / (PICO_GTA_WALK_FRAMES - 1);
            walking = true;
            leg_dirty = true;
        }
        if (leg_dirty)
        {
            // Swing pitches legs around the lateral hip axis
            const float swing = walking ? sinf(walk_phase) * 0.6f * walk_weight : 0.0f;
            const float c = cosf(swing);
            const float s = sinf(swing);
            for (int block = 0; block < 8; block++)
            {
                const float ss = (block & 1) ? -s : s;
                float knee_angle = 0.0f;
                if (walking && block >= 2 && block <= 5)
                {
                    const float knee_cycle = (block & 1) ? -sinf(walk_phase) : sinf(walk_phase);
                    if (knee_cycle > 0.0f)
                        knee_angle = knee_cycle * 0.65f * walk_weight;
                }
                const float knee_c = cosf(knee_angle);
                const float knee_s = sinf(knee_angle);
                const float knee_y = 0.711f + (0.344f - 0.711f) * c;
                const float knee_z = (0.344f - 0.711f) * ss;
                const int src = (block < 6) ? 132 + block * 12 : 354 + (block - 6) * 12;
                for (int k = 0; k < 12; k++)
                {
                    Triangle3D &b = leg_base[block * 12 + k];
                    const float oy1 = b.y1 - 0.711f;
                    const float oy2 = b.y2 - 0.711f;
                    const float oy3 = b.y3 - 0.711f;
                    float n1y = 0.711f + oy1 * c - b.z1 * ss;
                    float n1z = b.z1 * c + oy1 * ss;
                    float n2y = 0.711f + oy2 * c - b.z2 * ss;
                    float n2z = b.z2 * c + oy2 * ss;
                    float n3y = 0.711f + oy3 * c - b.z3 * ss;
                    float n3z = b.z3 * c + oy3 * ss;
                    if (block >= 2 && block <= 5)
                    {
                        const float dy1 = n1y - knee_y;
                        const float dz1 = n1z - knee_z;
                        const float dy2 = n2y - knee_y;
                        const float dz2 = n2z - knee_z;
                        const float dy3 = n3y - knee_y;
                        const float dz3 = n3z - knee_z;
                        n1y = knee_y + dy1 * knee_c - dz1 * knee_s;
                        n1z = knee_z + dz1 * knee_c + dy1 * knee_s;
                        n2y = knee_y + dy2 * knee_c - dz2 * knee_s;
                        n2z = knee_z + dz2 * knee_c + dy2 * knee_s;
                        n3y = knee_y + dy3 * knee_c - dz3 * knee_s;
                        n3z = knee_z + dz3 * knee_c + dy3 * knee_s;
                    }
                    sprite_3d->updateTriangle(src + k, b.x1, n1y, n1z, b.x2, n2y, n2z, b.x3, n3y, n3z,
                                              b.color, b.wireframe);
                }
            }
            const bool holding = city && city->hasEquippedWeapon();
            const float arm_angle = holding ? -0.55f
                                            : (walking ? sinf(walk_phase) * 0.45f * walk_weight : 0.0f);
            const float arm_c = cosf(arm_angle);
            const float arm_s = sinf(arm_angle);
            for (int block = 0; block < 6; block++)
            {
                const float arm_ss = holding ? arm_s
                                             : ((block == 1 || block >= 4) ? arm_s : -arm_s);
                for (int k = 0; k < 12; k++)
                {
                    Triangle3D &b = arm_base[block * 12 + k];
                    const float oy1 = b.y1 - 1.36f;
                    const float oy2 = b.y2 - 1.36f;
                    const float oy3 = b.y3 - 1.36f;
                    const float n1y = 1.36f + oy1 * arm_c - b.z1 * arm_ss;
                    const float n1z = b.z1 * arm_c + oy1 * arm_ss;
                    const float n2y = 1.36f + oy2 * arm_c - b.z2 * arm_ss;
                    const float n2z = b.z2 * arm_c + oy2 * arm_ss;
                    const float n3y = 1.36f + oy3 * arm_c - b.z3 * arm_ss;
                    const float n3z = b.z3 * arm_c + oy3 * arm_ss;
                    sprite_3d->updateTriangle(60 + block * 12 + k, b.x1, n1y, n1z, b.x2, n2y, n2z, b.x3, n3y, n3z,
                                              b.color, b.wireframe);
                }
            }
            leg_dirty = moving || walk_stop_frames > 0;
        }
    }
}
