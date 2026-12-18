#pragma once

void* cc_malloc(int nbytes, int user, int zero);
void cc_free(void* m, int user);
void cc_free_all(void);

#ifdef DESKTOP
#include <stddef.h>
void *cc_desktop_alloc(size_t size);
void cc_desktop_free(void *memory, size_t size);
#endif
