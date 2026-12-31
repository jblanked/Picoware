#pragma once
#include "../engine_config.hpp"
#include <stddef.h>
#include <stdbool.h>

#include ENGINE_MEM_INCLUDE

#ifdef ENGINE_STORAGE_INCLUDE
#include ENGINE_STORAGE_INCLUDE
#endif

#ifndef ENGINE_STORAGE_BUFFER_DEFAULT
#define ENGINE_STORAGE_BUFFER_DEFAULT 2048
#endif

typedef struct
{
    void *buffer;
    void *handle;
    size_t size;
    bool buffer_owned;
    bool handle_owned;
} StorageFile;

inline StorageFile *storageFileOpen(const char *file_path, size_t size, void *buffer, void *handle)
{
#ifndef ENGINE_STORAGE_INCLUDE
    (void)file_path;
    (void)size;
    (void)buffer;
    (void)handle;
    return nullptr;
#endif
    if (!size)
        size = ENGINE_STORAGE_BUFFER_DEFAULT;
    if (!file_path && !handle)
        return nullptr;
    StorageFile *file = (StorageFile *)ENGINE_MEM_MALLOC(sizeof(StorageFile));
    if (!file)
        return nullptr;
    file->buffer = nullptr;
    file->handle = nullptr;
    file->size = size;
    file->buffer_owned = false;
    file->handle_owned = false;
    if (!buffer)
    {
        file->buffer = ENGINE_MEM_MALLOC(size);
        if (!file->buffer)
        {
            ENGINE_MEM_FREE(file);
            return nullptr;
        }
        file->buffer_owned = true;
    }
    else
    {
        file->buffer = buffer;
    }
    if (!handle)
    {
#ifdef ENGINE_STORAGE_FILE_OPEN
        file->handle = ENGINE_STORAGE_FILE_OPEN(file_path);
        if (!file->handle)
        {
            if (file->buffer_owned)
                ENGINE_MEM_FREE(file->buffer);
            ENGINE_MEM_FREE(file);
            return nullptr;
        }
        file->handle_owned = true;
#else
        if (file->buffer_owned)
            ENGINE_MEM_FREE(file->buffer);
        ENGINE_MEM_FREE(file);
        return nullptr;
#endif
    }
    else
    {
        file->handle = handle;
    }
    return file;
}

inline void storageFileClose(StorageFile *file)
{
    if (!file)
        return;
#ifdef ENGINE_STORAGE_FILE_CLOSE
    if (file->handle_owned && file->handle)
        ENGINE_STORAGE_FILE_CLOSE(file->handle);
#endif
    if (file->buffer_owned && file->buffer)
        ENGINE_MEM_FREE(file->buffer);
    ENGINE_MEM_FREE(file);
}

inline size_t storageFileRead(StorageFile *file, size_t offset, size_t length = 0)
{
#if !defined(ENGINE_STORAGE_INCLUDE) || !defined(ENGINE_STORAGE_READ_FILE_CHUNK) || !defined(ENGINE_STORAGE_FILE_SEEK)
    (void)file;
    (void)offset;
    (void)length;
    return 0;
#else
    if (!file || !file->handle || !file->buffer || !file->size)
        return 0;
    if (!length)
        length = file->size;
    if (length > file->size)
        length = file->size;
    if (!ENGINE_STORAGE_FILE_SEEK(file->handle, offset))
        return 0;
    return ENGINE_STORAGE_READ_FILE_CHUNK(file->handle, file->buffer, length);
#endif
}
