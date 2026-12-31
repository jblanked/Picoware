#pragma once
#include <stddef.h>
#include <stdint.h>
#include "vector.hpp"
#include "draw.hpp"

#if defined(ENGINE_STORAGE_FILE_OPEN) && defined(ENGINE_STORAGE_FILE_SEEK) && defined(ENGINE_STORAGE_READ_FILE_CHUNK)
#include "storage.hpp"
#endif

class Image
{
public:
    Vector size; // Size of the image (width, height)

    Image();
    Image(const Vector &size, bool is_8bit, const void *data = nullptr, const char *path = "", bool useStorage = false);
    Image(const Vector &size, const void *data, const char *path, const uint8_t *mask, bool useStorage = false);
    Image(const Vector &size, bool is_8bit, uint32_t psram_address, bool useStorage = false);
    Image(const Vector &size, uint32_t psram_data_address, uint32_t psram_mask_address, bool useStorage = false);
    ~Image();
    Image(const Image &) = delete;
    Image &operator=(const Image &) = delete;

    size_t getDataSize() const;
    size_t getMaskSize() const;
    bool hasData() const;
    bool hasMask() const;
    bool setData(const void *data, size_t length);
    bool setMask(const uint8_t *mask, size_t length);
    bool setPath(const char *path);
    bool useStorageEnabled() const { return useStorage; }
#if defined(ENGINE_STORAGE_FILE_OPEN) && defined(ENGINE_STORAGE_FILE_SEEK) && defined(ENGINE_STORAGE_READ_FILE_CHUNK)
    bool setStorageFile(StorageFile *file);
    bool openStorage(const char *path, size_t buffer_size = 2048, void *buffer = nullptr, void *handle = nullptr);
    StorageFile *getStorageFile() const { return storageFile; }
#endif
    Image *copyOwned() const;

    bool getData(void *buffer, size_t buffer_size) const; // get raw pixel data (from file, memory, or psram)
    bool getMask(void *buffer, size_t buffer_size) const; // get raw mask data (from file, memory, or psram)
    void render(Draw *draw, const Vector &position);      // render the image at a given position
    void render(Draw *draw, int16_t x, int16_t y);        // render the image at a given position
    void renderMasked(Draw *draw, int16_t x, int16_t y, uint16_t dst_width, uint16_t dst_height);

private:
    const void *data; // Pointer to the image data (raw pixel data)
    const uint8_t *mask = nullptr;
    bool is_8bit;     // Flag to indicate if the image uses 8-bit graphics
    const char *path; // Path to the image file
    uint8_t *owned_data;
    size_t owned_data_size;
    uint8_t *owned_mask;
    size_t owned_mask_size;
    char *owned_path;
    uint32_t psram_address;
    uint32_t psram_mask_address;
#if defined(ENGINE_STORAGE_FILE_OPEN) && defined(ENGINE_STORAGE_FILE_SEEK) && defined(ENGINE_STORAGE_READ_FILE_CHUNK)
    mutable StorageFile *storageFile;
    mutable bool storageOwned;
#endif
    bool useStorage;
};