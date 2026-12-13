#include "world.hpp"
#include <math.h>

namespace picogta
{

    World::World()
        : vehicleCount(0), personCount(0), vehicleBase(0), personBase(0),
          genericBase(0), vehicleEnd(0), personEnd(0), genericOccupancy(0),
          freeHead(0xFFFF), freeCount(0)
    {
        clearMask();
        for (uint16_t i = 0; i < PICO_GTA_WORLD_ITEMS_MAX; ++i)
        {
            items[i].x = 0;
            items[i].y = 0;
            items[i].flags = WORLD_ITEM_FREE;
            items[i].heading = (uint8_t)((i >> 2) & WORLD_HEADING_PHASE_MASK);
        }
    }

    void World::configure(uint16_t vehicles, uint16_t persons)
    {
        if (vehicles + persons > PICO_GTA_WORLD_ITEMS_MAX)
            return;
        vehicleCount = vehicles;
        personCount = persons;
        vehicleBase = 0;
        personBase = vehicles;
        vehicleEnd = vehicles;
        personEnd = vehicles + persons;
        genericBase = vehicles + persons;

        clearMask();
        freeHead = 0xFFFF;
        freeCount = 0;
        genericOccupancy = 0;
        for (uint16_t i = 0; i < PICO_GTA_WORLD_ITEMS_MAX; ++i)
        {
            if (i < genericBase)
            {
                items[i].x = 0;
                items[i].y = 0;
                items[i].flags = WORLD_ITEM_HOT;
                setMaskBit(i);
            }
            else
            {
                items[i].x = (int16_t)freeHead; // link stored in x
                items[i].y = 0;
                items[i].flags = WORLD_ITEM_FREE;
                freeHead = i;
                ++freeCount;
            }
        }
    }

    uint16_t World::findNearbyCold(uint8_t subtype, float px, float pz,
                                   float radius, float halfLimit) const
    {
        const float radiusSq = radius * radius;
        for (uint16_t slot = genericBase; slot < PICO_GTA_WORLD_ITEMS_MAX; ++slot)
        {
            const uint8_t flags = items[slot].flags;
            if ((flags & (uint8_t)(WORLD_ITEM_FREE | WORLD_ITEM_COLD)) != WORLD_ITEM_COLD)
                continue;
            if ((flags & WORLD_ITEM_SUBMASK) != subtype)
                continue;
            float x = 0.0f;
            float z = 0.0f;
            readPosition(slot, x, z);
            if (x < -halfLimit || x > halfLimit || z < -halfLimit || z > halfLimit)
                continue; // out of world
            const float dx = x - px;
            const float dz = z - pz;
            if (dx * dx + dz * dz <= radiusSq)
                return slot;
        }
        return 0xFFFF;
    }

    bool World::isActive(uint16_t slot) const
    {
        return slot < PICO_GTA_WORLD_ITEMS_MAX &&
               (activeMask[slot >> 3] & (uint8_t)(1u << (slot & 7))) != 0;
    }

    bool World::isCold(uint16_t slot) const
    {
        const uint8_t flags =
            slot < PICO_GTA_WORLD_ITEMS_MAX
                ? items[slot].flags
                : (uint8_t)WORLD_ITEM_FREE;
        return (flags & (uint8_t)(WORLD_ITEM_FREE | WORLD_ITEM_COLD)) == WORLD_ITEM_COLD;
    }

    bool World::isHot(uint16_t slot) const
    {
        return slot < PICO_GTA_WORLD_ITEMS_MAX &&
               (items[slot].flags & WORLD_ITEM_HOT) != 0;
    }

    bool World::isVehicle(uint16_t slot) const
    {
        return slot < PICO_GTA_WORLD_ITEMS_MAX &&
               (items[slot].flags & WORLD_ITEM_SUBMASK) == WORLD_SUBTYPE_VEHICLE;
    }

    bool World::needsRespawn(uint16_t slot) const
    {
        return slot < PICO_GTA_WORLD_ITEMS_MAX &&
               (items[slot].flags & WORLD_ITEM_RESPAWN) != 0;
    }

    bool World::readPosition(uint16_t slot, float &x, float &z) const
    {
        if (slot >= PICO_GTA_WORLD_ITEMS_MAX)
            return false;
        x = items[slot].x / (float)PICO_GTA_WORLD_QUANT_SCALE;
        z = items[slot].y / (float)PICO_GTA_WORLD_QUANT_SCALE;
        return true;
    }

    void World::releaseGeneric(uint16_t slot)
    {
        if (slot < genericBase || slot >= PICO_GTA_WORLD_ITEMS_MAX)
            return;
        const uint8_t flags = items[slot].flags;
        if ((flags & (uint8_t)(WORLD_ITEM_FREE | WORLD_ITEM_COLD)) != WORLD_ITEM_COLD)
            return;
        if (genericOccupancy > 0)
            --genericOccupancy;
        clearMaskBit(slot);
        items[slot].x = (int16_t)freeHead; // link stored in x
        items[slot].y = 0;
        items[slot].flags = WORLD_ITEM_FREE;
        freeHead = slot;
        ++freeCount;
    }

    void World::setFlags(uint16_t slot, uint8_t flags)
    {
        if (slot < PICO_GTA_WORLD_ITEMS_MAX)
            items[slot].flags = flags;
    }

    void World::setHeading(uint16_t slot, float dirX, float dirZ)
    {
        if (slot >= PICO_GTA_WORLD_ITEMS_MAX)
            return;
        uint8_t heading = (uint8_t)(items[slot].heading & WORLD_HEADING_PHASE_MASK);
        const bool vertical = fabsf(dirZ) >= fabsf(dirX);
        if (vertical)
            heading |= WORLD_HEADING_AXIS_Z;
        else
            heading &= (uint8_t)~WORLD_HEADING_AXIS_Z;
        const float forward = vertical ? dirZ : dirX;
        if (forward < 0.0f)
            heading |= WORLD_HEADING_NEGATIVE;
        items[slot].heading = heading;
    }

    uint16_t World::spawnGeneric(uint8_t subtype, float x, float z,
                                 float dirX, float dirZ)
    {
        if (genericOccupancy >= PICO_GTA_WORLD_GENERIC_MAX || freeHead == 0xFFFF)
            return 0xFFFF;
        const uint16_t slot = freeHead;
        if (slot >= PICO_GTA_WORLD_ITEMS_MAX)
            return 0xFFFF;
        freeHead = (uint16_t)items[slot].x;
        --freeCount;
        ++genericOccupancy;
        items[slot].flags = 0; // clear stale RESPAWN bits
        items[slot].x = 0;
        items[slot].y = 0;
        storePosition(slot, x, z);
        setHeading(slot, dirX, dirZ);
        items[slot].flags = (uint8_t)((subtype & WORLD_ITEM_SUBMASK) | WORLD_ITEM_COLD);
        setMaskBit(slot);
        return slot;
    }

    // Clamp to int16 range before scaling
    void World::storePosition(uint16_t slot, float x, float z)
    {
        if (slot >= PICO_GTA_WORLD_ITEMS_MAX)
            return;
        const float bound = 4095.0f / (float)PICO_GTA_WORLD_QUANT_SCALE;
        if (x > bound)
            x = bound;
        else if (x < -bound)
            x = -bound;
        if (z > bound)
            z = bound;
        else if (z < -bound)
            z = -bound;
        items[slot].x = (int16_t)(x * (float)PICO_GTA_WORLD_QUANT_SCALE);
        items[slot].y = (int16_t)(z * (float)PICO_GTA_WORLD_QUANT_SCALE);
    }

    void World::tickCold(uint32_t frame, float halfLimit)
    {
        const int32_t bound = (int32_t)(halfLimit * (float)PICO_GTA_WORLD_QUANT_SCALE);
        const int16_t stepVehicle = quantizedStep(coldStepVehicle);
        const int16_t stepPerson = quantizedStep(coldStepPerson);
        const uint32_t phase = frame & (uint32_t)(PICO_GTA_WORLD_COLD_PERIOD - 1);
        for (uint16_t slot = genericBase; slot < PICO_GTA_WORLD_ITEMS_MAX; ++slot)
        {
            const uint8_t flags = items[slot].flags;
            if ((flags & (uint8_t)(WORLD_ITEM_FREE | WORLD_ITEM_COLD)) != WORLD_ITEM_COLD)
                continue;
            if ((uint32_t)((items[slot].heading & WORLD_HEADING_PHASE_MASK) >> 2) != phase)
                continue;

            const bool vertical = (items[slot].heading & WORLD_HEADING_AXIS_Z) != 0;
            const int16_t step =
                ((flags & WORLD_ITEM_SUBMASK) == WORLD_SUBTYPE_PEDESTRIAN) ? stepPerson : stepVehicle;
            const int16_t delta =
                (items[slot].heading & WORLD_HEADING_NEGATIVE) ? step : (int16_t)-step;
            int16_t &coord = vertical ? items[slot].y : items[slot].x;
            const int32_t next = (int32_t)coord + delta;
            const int32_t clamped = next < -bound ? -bound : (next > bound ? bound : next);
            coord = (int16_t)clamped;
            if (clamped <= -bound || clamped >= bound)
                releaseGeneric(slot); // retire out-of-bounds record
        }
    }

    void World::clearMask()
    {
        for (uint16_t i = 0; i < (PICO_GTA_WORLD_ITEMS_MAX + 7) / 8; ++i)
            activeMask[i] = 0;
    }

    void World::clearMaskBit(uint16_t slot)
    {
        if (slot < PICO_GTA_WORLD_ITEMS_MAX)
            activeMask[slot >> 3] &= (uint8_t)~(1u << (slot & 7));
    }

    int16_t World::quantizedStep(float step) const
    {
        const int32_t q = (int32_t)(step * (float)PICO_GTA_WORLD_QUANT_SCALE);
        return (int16_t)(q < -32767 ? -32767 : (q > 32767 ? 32767 : q));
    }

    void World::setMaskBit(uint16_t slot)
    {
        if (slot < PICO_GTA_WORLD_ITEMS_MAX)
            activeMask[slot >> 3] |= (uint8_t)(1u << (slot & 7));
    }

} // namespace picogta
