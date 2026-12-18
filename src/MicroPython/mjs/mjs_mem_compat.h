// Redirect MJS allocations to MicroPython GC heap.

#ifndef MJS_MEM_COMPAT_H
#define MJS_MEM_COMPAT_H

#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

// Forward-declare MicroPython allocators.
void *m_malloc_maybe(size_t num_bytes);
void *m_malloc0(size_t num_bytes);
void *m_realloc_maybe(void *ptr, size_t new_num_bytes, bool allow_move);
void m_free(void *ptr);

// Redirect standard allocators to MicroPython variants.
#define malloc m_malloc_maybe
static inline void *mjs_realloc_wrapper(void *p, size_t sz) { return m_realloc_maybe(p, sz, true); }
#define realloc mjs_realloc_wrapper
#define free m_free
#define calloc mjs_calloc_wrapper
static inline void *mjs_calloc_wrapper(size_t n, size_t size)
{
    void *ptr = m_malloc_maybe(n * size);
    if (ptr)
        memset(ptr, 0, n * size);
    return ptr;
}

#endif // MJS_MEM_COMPAT_H
