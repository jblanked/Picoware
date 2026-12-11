#include "time.hpp"

namespace picogta
{
    Time::Time() : time(TICKS_PER_DAY / 2) {} // Start at midday (12:00)

    Time::~Time() {}

    void Time::blendSky(uint16_t ticks, uint16_t &color, float &darkness) const
    {
        size_t segment = 0;
        while (segment + 1 < sizeof(SKY_KEYFRAMES) / sizeof(SKY_KEYFRAMES[0]) - 1 &&
               ticks >= SKY_KEYFRAMES[segment + 1].ticks)
            ++segment;
        const SkyKeyframe &a = SKY_KEYFRAMES[segment];
        const SkyKeyframe &b = SKY_KEYFRAMES[segment + 1];
        const float span = (float)(b.ticks - a.ticks);
        const float t = span > 0.0f ? (float)(ticks - a.ticks) / span : 0.0f;
        color = a.color == b.color ? a.color : picogtaBlendRGB565(a.color, b.color, t);
        darkness = a.darkness + (b.darkness - a.darkness) * t;
    }

    uint16_t Time::getTime() const
    {
        return time % TICKS_PER_DAY;
    }

    uint32_t Time::getTimeInTicks() const
    {
        return time;
    }

    bool Time::getTimeIn24HourFormat(uint8_t &hours, uint8_t &minutes) const
    {
        uint16_t ticks = getTime();
        hours = (ticks * 24) / TICKS_PER_DAY;            // Scale ticks to 24 hours
        minutes = ((ticks * 1440) / TICKS_PER_DAY) % 60; // Scale ticks to 1440 minutes and get the remainder for minutes
        return true;
    }

    TimeOfDay Time::getTimeOfDay() const
    {
        // Tick 0 is midnight, so daylight runs from 06:00 to 18:00.
        const uint16_t t = time % TICKS_PER_DAY;
        return (t >= TICKS_PER_DAY / 4 && t < TICKS_PER_DAY * 3 / 4) ? TIME_DAY : TIME_NIGHT;
    }

    uint16_t Time::getSkyColor() const
    {
        uint16_t color = 0;
        float darkness = 0.0f;
        blendSky(getTime(), color, darkness);
        return color;
    }

    float Time::getDarkness() const
    {
        uint16_t color = 0;
        float darkness = 0.0f;
        blendSky(getTime(), color, darkness);
        return darkness;
    }

    void Time::set(uint32_t newTime)
    {
        time = newTime;
    }

    bool Time::setTimeOfDay(TimeOfDay timeOfDay)
    {
        if (timeOfDay == TIME_DAY)
        {
            time = TICKS_PER_DAY / 2; // Midday (12:00)
        }
        else if (timeOfDay == TIME_NIGHT)
        {
            time = 0; // Midnight (00:00)
        }
        else
        {
            return false; // Invalid time of day
        }
        return true;
    }

    bool Time::setTimeIn24HourFormat(uint8_t hours, uint8_t minutes)
    {
        if (hours >= 24 || minutes >= 60)
            return false; // Invalid time

        time = (hours * 60 + minutes) * TICKS_PER_DAY / 1440; // Scale hours and minutes to ticks
        return true;
    }

    void Time::reset()
    {
        time = TICKS_PER_DAY / 2; // Back to midday (12:00)
    }

    void Time::tick()
    {
        time++;
    }

} // namespace picogta