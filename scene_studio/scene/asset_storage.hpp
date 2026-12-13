#pragma once
#include <cstddef>
size_t assetStorageSize(const char *path);
size_t assetStorageRead(const char *path, void *target, size_t count);
