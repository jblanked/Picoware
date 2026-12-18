#pragma once
#include <stdint.h>

#ifndef PICO_GTA_WORLD_ITEMS_MAX
#define PICO_GTA_WORLD_ITEMS_MAX 2048
#endif
#ifndef PICO_GTA_WORLD_QUANT_SCALE
#define PICO_GTA_WORLD_QUANT_SCALE 8 // 1/8 unit per LSB
#endif
#ifndef PICO_GTA_WORLD_COLD_PERIOD
#define PICO_GTA_WORLD_COLD_PERIOD 4 // must be a power of 2
#endif
#ifndef PICO_GTA_WORLD_GENERIC_MAX
#define PICO_GTA_WORLD_GENERIC_MAX 64
#endif

namespace picogta
{

enum WorldItemFlags : uint8_t
{
    WORLD_ITEM_FREE = 0 << 4, // x holds free-list link
    WORLD_ITEM_HOT = 1 << 4,
    WORLD_ITEM_COLD = 2 << 4,
    WORLD_ITEM_RESPAWN = 4 << 4, // out of bounds
    WORLD_ITEM_SUBMASK = 0x0F,
};

enum WorldSubtype : uint8_t
{
    WORLD_SUBTYPE_VEHICLE = 1,
    WORLD_SUBTYPE_PEDESTRIAN = 2,
};

// axis, sign, phase bits
enum WorldHeadingBits : uint8_t
{
    WORLD_HEADING_AXIS_Z = 0x01,
    WORLD_HEADING_NEGATIVE = 0x02,
    WORLD_HEADING_PHASE_MASK = 0x0C,
};

typedef struct
{
    int16_t x; // x * 8
    int16_t y; // z * 8; link while FREE
    uint8_t flags;
    uint8_t heading;
} WorldItem; // 6 bytes, no padding

static_assert(sizeof(WorldItem) == 6, "WorldItem must stay 6 bytes");

class World
{
public:
    WorldItem items[PICO_GTA_WORLD_ITEMS_MAX];
    uint8_t activeMask[(PICO_GTA_WORLD_ITEMS_MAX + 7) / 8];

    uint16_t vehicleCount;
    uint16_t personCount;
    uint16_t vehicleBase;
    uint16_t personBase;
    uint16_t genericBase; // first entity-less slot
    uint16_t vehicleEnd;
    uint16_t personEnd;

    // Dead-reckoning steps per tick
    float coldStepVehicle = 1.5f;
    float coldStepPerson = 0.45f;

    uint16_t genericOccupancy; // capped at PICO_GTA_WORLD_GENERIC_MAX

    uint16_t freeHead; // 0xFFFF = empty
    uint16_t freeCount;

    World();

    // Pool HOT, rest free list
    void configure(uint16_t vehicles, uint16_t persons);

    // Returns 0xFFFF if none
    uint16_t findNearbyCold(uint8_t subtype, float px, float pz,
                            float radius, float halfLimit) const;

    bool isActive(uint16_t slot) const;
    bool isCold(uint16_t slot) const;
    bool isHot(uint16_t slot) const;
    bool isVehicle(uint16_t slot) const;
    bool needsRespawn(uint16_t slot) const;

    bool readPosition(uint16_t slot, float &x, float &z) const;

    void releaseGeneric(uint16_t slot);

    void setFlags(uint16_t slot, uint8_t flags);

    // Keeps phase bits
    void setHeading(uint16_t slot, float dirX, float dirZ);

    // Entity-less generic slots
    uint16_t spawnGeneric(uint8_t subtype, float x, float z, float dirX, float dirZ);

    void storePosition(uint16_t slot, float x, float z);

    // Staggered cold dead-reckoning
    void tickCold(uint32_t frame, float halfLimit);

private:
    void clearMask();
    void clearMaskBit(uint16_t slot);
    int16_t quantizedStep(float step) const;
    void setMaskBit(uint16_t slot);
};

} // namespace picogta
