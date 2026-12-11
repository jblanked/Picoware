#pragma once
#include "general.hpp"

namespace picogta
{
    class Time
    {
    public:
        Time();
        ~Time();

        uint16_t getTime() const;                                           // Get the current time in ticks (modulo TICKS_PER_DAY)
        uint32_t getTimeInTicks() const;                                    // Get the current time value
        bool getTimeIn24HourFormat(uint8_t &hours, uint8_t &minutes) const; // Get the current time in 24-hour format (hours and minutes)
        TimeOfDay getTimeOfDay() const;                                     // Get the current time of day (day or night)
        uint16_t getSkyColor() const;                                       // Sky tint that blends night, dawn, day and dusk
        float getDarkness() const;                                          // Ambient dimming 0.0 (midday) to 1.0 (midnight)
        void set(uint32_t time);                                            // Set time to a specific value
        bool setTimeOfDay(TimeOfDay timeOfDay);                             // Set time based on time of day (day or night)
        bool setTimeIn24HourFormat(uint8_t hours, uint8_t minutes);         // Set time using 24-hour format (hours and minutes)
        void reset();                                                       // Reset time to 0
        void tick();                                                        // Advance time by one tick

    private:
        void blendSky(uint16_t ticks, uint16_t &color, float &darkness) const; // Blend sky color and darkness based on the given time in ticks
        uint32_t time;

        struct SkyKeyframe
        {
            uint32_t ticks;
            uint16_t color; // RGB565
            float darkness;
        };

        // One in-game day sampled at midnight and noon.
        static constexpr SkyKeyframe SKY_KEYFRAMES[] = {
            {0, 0x28C8, 1.0f},                 // midnight: dark gray, full darkness
            {TICKS_PER_DAY / 2, 0x5D9F, 0.0f}, // noon: light blue (landscape::COLOR_SKY)
            {TICKS_PER_DAY, 0x28C8, 1.0f},     // midnight again
        };
    };
} // namespace picogta