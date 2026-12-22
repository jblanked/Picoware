#pragma once
#include "pico-game-engine/engine/entity.hpp"

class PicoGTA;

class PicoGTAPedestrian : public Entity
{
public:
    PicoGTAPedestrian(PicoGTA *city, int index, const char *name, Vector position, uint16_t color);
    ~PicoGTAPedestrian() override;

    float getDirectionX() const { return direction.x; }
    float getDirectionZ() const { return direction.z; }
    int getIndex() const { return index; }
    int getLeg() const { return leg; }
    float getSidestepOffset() const { return sidestepOffset; }
    int getTurnCount() const { return turnCount; }
    float getWalkSpeed() const { return speed; }
    void collision(Entity *other, Game *game) override;
    void render(Draw *draw, Game *game) override;
    void cancelSidestep()
    {
        sidestepping = false;
        sidestepSide = 1;
        sidestepOffset = 0.0f;
    }
    void startSidestep() { sidestepping = true; }
    bool isSidestepping() const { return sidestepping; }
    int getSidestepSide() const { return sidestepSide; }
    void setSidestepSide(int side) { sidestepSide = side; }
    void keepOnSidewalk();
    void setSidestepOffset(float offset)
    {
        sidestepOffset = offset > 0.0f ? offset : 0.0f;
        if (sidestepOffset == 0.0f)
            sidestepping = false;
    }
    void setDirection(float x, float z);
    void setTarget(float x, float z)
    {
        end_position.x = x;
        end_position.y = z;
    }
    void resetCollisionState()
    {
        collisionCooldown = 0;
        cancelSidestep();
    }
    void setLeg(int newLeg) { leg = newLeg; }
    void setTurnCount(int count) { turnCount = count; }
    void setWalkSpeed(float walkSpeed) { speed = walkSpeed; }
    void update(Game *game) override;
    void update3DSpritePosition() override;

private:
    PicoGTA *city;
    int index;
    int leg;
    int turnCount;
    bool is_woman;
    bool leg_dirty;
    float walk_phase;
    float walk_phase_step;
    float leg_pivot_y;
    float knee_pivot_y;
    float arm_pivot_y;
    int walk_stop_frames;
    int leg_count;
    int arm_count;
    int collisionCooldown;
    bool sidestepping;
    int sidestepSide;
    float sidestepOffset;
    int outfit_id;
    bool pose_walking;
    float pose_weight;
    bool pose_stale;

    Sprite3D *unit_model;
    Sprite3D *outfit_texture;
};