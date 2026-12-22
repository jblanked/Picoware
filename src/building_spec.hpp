#pragma once
#include "general.hpp"

#ifdef PICO_GTA_HAS_PSRAM
#include "pico-game-engine/engine/triangle_psram.hpp"
#endif

struct PicoGTABuildingSpecRAM
{
public:
    int getCol() const { return col; }
    int getRow() const { return row; }
    int getSlot() const { return slot; }
    float getDepth() const { return depth; }
    float getDistance() const { return distance; }
    float getHeight() const { return height; }
    uint16_t getRoofColor() const { return roofColor; }
    int getType() const { return type; }
    uint8_t getVariant() const { return variant; }
    uint8_t getFacing() const { return facing; }
    uint16_t getWallColor() const { return wallColor; }
    float getWidth() const { return width; }
    float getX() const { return x; }
    float getZ() const { return z; }

private:
    friend class PicoGTALandscape;

    int col;
    int row;
    int slot;
    float depth;
    float distance;
    float height;
    uint16_t roofColor;
    int type;
    uint8_t variant;
    uint8_t facing;
    uint16_t wallColor;
    float width;
    float x;
    float z;
};

#ifdef PICO_GTA_HAS_PSRAM
struct PicoGTABuildingSpecPSRAM
{
public:
    enum : uint32_t
    {
        INVALID = 0xFFFFFFFFu
    };

    PicoGTABuildingSpecPSRAM() : address(INVALID) {}
    explicit PicoGTABuildingSpecPSRAM(uint32_t address) : address(address) {}

    bool isValid() const { return address != INVALID; }
    uint32_t getAddress() const { return address; }

    PicoGTABuildingSpecPSRAM at(uint32_t index) const
    {
        if (!isValid())
            return PicoGTABuildingSpecPSRAM();
        return PicoGTABuildingSpecPSRAM(address + index * (uint32_t)sizeof(PicoGTABuildingSpecRAM));
    }

    bool read(PicoGTABuildingSpecRAM &ram) const
    {
        if (!isValid())
            return false;
        ENGINE_PSRAM_READ(address, &ram, sizeof(PicoGTABuildingSpecRAM));
        return true;
    }
    bool set(const PicoGTABuildingSpecRAM &ram) const
    {
        if (!isValid())
            return false;
        ENGINE_PSRAM_WRITE(address, &ram, sizeof(PicoGTABuildingSpecRAM));
        return true;
    }

    static void retain() { TrianglePSRAM::retain(); }
    static void release() { TrianglePSRAM::release(); }

    // Allocates from the shared PSRAM arena
    static uint32_t reserve(uint32_t count)
    {
        if (count == 0 || count > 0xFFFFFFFFu / (uint32_t)sizeof(PicoGTABuildingSpecRAM))
            return INVALID;
        return TrianglePSRAM::reserveBytes(count * (uint32_t)sizeof(PicoGTABuildingSpecRAM));
    }

private:
    uint32_t address;
};
typedef PicoGTABuildingSpecPSRAM PicoGTABuildingSpec;
#else
typedef PicoGTABuildingSpecRAM PicoGTABuildingSpec;
#endif