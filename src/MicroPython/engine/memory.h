#pragma once

#ifdef __cplusplus
extern "C"
{
#endif

#include "py/runtime.h"
#include <stddef.h>
#include <stdlib.h>

    extern bool mp_engine_gc_ready;

    // Route C++ allocations through MicroPython GC once ready.
    // Falls back to malloc/free before gc_init() runs (e.g. NVS
    // flash boot allocations in nvs_page.cpp:59,68), preventing
    // a NULL mp_thread_get_state() crash in gc_free.
    // Also provides _ZdlPvj/_ZdaPv missing from picolibc.

    inline bool mp_allocator_ready(void)
    {
#if !defined(PANCAKE) && !defined(WAVESHARE_C5_3_5) && !defined(WAVESHARE_2_06) && !defined(V8) && !defined(POOM) && !defined(WAVESHARE_C6_2_06) && !defined(PICOCALC_ESP32_P4)
        return true;
#else
    return mp_engine_gc_ready;
#endif
    }

#ifdef __cplusplus
} // extern "C"

#include <cstddef>
#include <cstdlib>

// new/delete pair is matched at runtime by mp_allocator_ready();
// GCC cannot see that, so silence the false positive
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmismatched-new-delete"

// The RP2 SDK also defines global new/delete using the C heap. Keep both
// sides of engine allocations on the MicroPython heap even in size builds.
#if defined(PICO_RP2040) || defined(PICO_RP2350)
#define ENGINE_ALLOC_INLINE inline MP_ALWAYSINLINE
#else
#define ENGINE_ALLOC_INLINE inline
#endif

ENGINE_ALLOC_INLINE void *operator new(std::size_t size)
{
    if (mp_allocator_ready())
    {
        return m_new_maybe(uint8_t, size);
    }
    return std::malloc(size);
}

ENGINE_ALLOC_INLINE void *operator new[](std::size_t size)
{
    if (mp_allocator_ready())
    {
        return m_new_maybe(uint8_t, size);
    }
    return std::malloc(size);
}

ENGINE_ALLOC_INLINE void operator delete(void *p) noexcept
{
    if (p)
    {
        if (mp_allocator_ready())
        {
            m_del(uint8_t, (uint8_t *)p, 1);
        }
        else
        {
            std::free(p);
        }
    }
}

ENGINE_ALLOC_INLINE void operator delete[](void *p) noexcept
{
    if (p)
    {
        if (mp_allocator_ready())
        {
            m_del(uint8_t, (uint8_t *)p, 1);
        }
        else
        {
            std::free(p);
        }
    }
}

ENGINE_ALLOC_INLINE void operator delete(void *p, std::size_t) noexcept
{
    if (p)
    {
        if (mp_allocator_ready())
        {
            m_del(uint8_t, (uint8_t *)p, 1);
        }
        else
        {
            std::free(p);
        }
    }
}

ENGINE_ALLOC_INLINE void operator delete[](void *p, std::size_t) noexcept
{
    if (p)
    {
        if (mp_allocator_ready())
        {
            m_del(uint8_t, (uint8_t *)p, 1);
        }
        else
        {
            std::free(p);
        }
    }
}

#undef ENGINE_ALLOC_INLINE
#pragma GCC diagnostic pop
#endif
