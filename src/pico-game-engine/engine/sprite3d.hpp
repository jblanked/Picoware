#pragma once
#include <stddef.h>
#include "triangle3d.hpp"
#include "vector.hpp"
#include "../engine_config.hpp"
#include "math.h"
#include "storage.hpp"

#ifdef ENGINE_USE_PSRAM
#include "triangle_psram.hpp"
#endif

#include ENGINE_MEM_INCLUDE

#ifndef ENGINE_MAX_TRIANGLES_PER_SPRITE
#define ENGINE_MAX_TRIANGLES_PER_SPRITE 64
#endif

#ifndef ENGINE_SPRITE3D_PSRAM_DEFAULT
#define ENGINE_SPRITE3D_PSRAM_DEFAULT true
#endif

typedef enum
{
    SPRITE_HUMANOID = 0,
    SPRITE_TREE = 1,
    SPRITE_HOUSE = 2,
    SPRITE_PILLAR = 3,
    SPRITE_CUSTOM = 4
} SpriteType;

class Sprite3D
{
private:
    bool active;
    Vector position;
#ifdef ENGINE_USE_PSRAM
    bool psramAllowed;
    bool psramRetained;
#endif
    float rotation_y;
    float scale_factor;
    bool depthSortEnabled;
    uint16_t triangle_capacity;
    uint16_t triangle_count;
    Triangle3D *triangles;
    float *triangleUvs;
    uint16_t uvTriangleCount;
    uint16_t *textureData;
    bool textureShared;
    uint32_t texturePsramAddress;
    uint16_t textureWidth;
    uint16_t textureHeight;
#ifdef ENGINE_USE_PSRAM
    TrianglePSRAM psramTriangles;
#endif
    SpriteType type;
#ifdef ENGINE_ALLOW_STORAGE_SPRITES
    StorageFile *storageFile;
    StorageFile *textureStorageFile;
    StorageFile *uvStorageFile;
    bool storageTriangles;
    bool storageTexture;
    bool storageUVs;
    bool storageOwned;
    bool textureStorageOwned;
    bool uvStorageOwned;
#endif
    bool useStorage;

    bool loadTriangle(uint16_t index, Triangle3D &out) const;
    bool reserveExtra(uint16_t extra);
    bool storeTriangle(uint16_t index, const Triangle3D &triangle);
    void transformVertex(float x, float y, float z, float cos_a, float sin_a,
                         float &out_x, float &out_y, float &out_z) const;

public:
    Sprite3D(bool psramAllowed = ENGINE_SPRITE3D_PSRAM_DEFAULT, bool useStorage = false);
    ~Sprite3D();

    Sprite3D(const Sprite3D &) = delete;
    Sprite3D &operator=(const Sprite3D &) = delete;

    bool addTriangle(const Triangle3D &triangle);
    bool addTriangle(float x1, float y1, float z1, float x2, float y2, float z2, float x3, float y3, float z3, uint16_t color = 0x0000, bool wireframe = false);
    bool bakeTransform();
    void clear();
    void clearTriangles();
    bool createHumanoid(float height = 1.8f, uint16_t color = 0x0000, bool wireframe = false);
    bool createTree(float height = 2.0f, uint16_t color = 0x0000, bool wireframe = false);
    bool createHouse(float width = 2.0f, float height = 2.5f, uint16_t color = 0x0000, bool wireframe = false);
    bool createPillar(float height = 3.0f, float radius = 0.3f, uint16_t color = 0x0000, bool wireframe = false);
    bool createWall(float x, float y, float z, float width = 4.0f, float height = 1.5f, float depth = 0.2f, uint16_t color = 0x0000, bool wireframe = false);
    bool createCube(float x, float y, float z, float width, float height, float depth, uint16_t color = 0x0000, bool wireframe = false);
    bool createCylinder(float x, float y, float z, float radius, float height, uint8_t segments, uint16_t color = 0x0000, bool wireframe = false);
    bool createSphere(float x, float y, float z, float radius, uint8_t segments, uint16_t color = 0x0000, bool wireframe = false);
    bool createTriangularPrism(float x, float y, float z, float width, float height, float depth, uint16_t color = 0x0000, bool wireframe = false);
    bool fromPath(const char *path, bool wireframe = false);
    bool fromUVPath(const char *path);
    bool fromTexturePath(const char *path, uint16_t width, uint16_t height);
    bool getTexture(const uint16_t *&pixels, uint16_t &width, uint16_t &height) const;
    bool getTexture(void *buffer, size_t buffer_size) const;
    uint32_t getTexturePsramAddress() const { return texturePsramAddress; }
    Vector getPosition() const { return position; }
    bool getTriangle(uint16_t index, Triangle3D &out) const;
    bool getTriangle(uint16_t index, float &x1, float &y1, float &z1,
                     float &x2, float &y2, float &z2,
                     float &x3, float &y3, float &z3, uint16_t &color, bool &wireframe) const;
    bool getWorldTriangle(uint16_t index, Triangle3D &out) const;
    bool getWorldTriangles(uint16_t first, Triangle3D *out, uint16_t count) const;
#ifdef ENGINE_USE_PSRAM
    bool getPsramAllowed() const { return psramAllowed; }
#endif
    float getRotation() const { return rotation_y; }
    float getScale() const { return scale_factor; }
    bool getTransformedTriangle(uint16_t index, const Vector &camera_pos, Triangle3D &out, float camera_height = 0.5f) const;
    bool getTriangleUVs(uint16_t index, float uv[6]) const;
    bool getUseStorage() const { return useStorage; }
    bool hasTexture() const
    {
#ifdef ENGINE_ALLOW_STORAGE_SPRITES
        return (textureData != nullptr || texturePsramAddress != 0xFFFFFFFFu || storageTexture) && textureWidth > 0 && textureHeight > 0;
#else
        return (textureData != nullptr || texturePsramAddress != 0xFFFFFFFFu) && textureWidth > 0 && textureHeight > 0;
#endif
    }
    uint16_t getTriangleCount() const { return triangle_count; }
    SpriteType getType() const { return type; }
    bool initializeAsHouse(Vector pos, float width, float height, float rot, uint16_t color = 0x0000, bool wireframe = false);
    bool initializeAsHumanoid(Vector pos, float height, float rot, uint16_t color = 0x0000, bool wireframe = false);
    bool initializeAsPillar(Vector pos, float height, float radius, uint16_t color = 0x0000, bool wireframe = false);
    bool initializeAsTree(Vector pos, float height, uint16_t color = 0x0000, bool wireframe = false);
    bool isActive() const { return active; }
    void positionSet(float x, float y, float z);
    bool reserveTriangles(uint16_t count);
    void setActive(bool state) { active = state; }
    void setPosition(Vector pos) { position = pos; }
    void setRotation(float rot) { rotation_y = rot; }
    void setScale(float scale) { scale_factor = scale; }
    void setDepthSortEnabled(bool enabled) { depthSortEnabled = enabled; }
    void setWireframe(bool wireframe);
    bool shareTexture(const Sprite3D *source);
    bool toPath(const char *path) const;
#ifdef ENGINE_ALLOW_STORAGE_SPRITES
    bool setStorageFile(StorageFile *file);
    bool openStorage(const char *path, size_t buffer_size = 2048, void *buffer = nullptr, void *handle = nullptr);
    StorageFile *getStorageFile() const { return storageFile; }
    bool shareStorageFile(const Sprite3D *source);
#endif
    bool isDepthSortEnabled() const { return depthSortEnabled; }
    bool updateTriangle(uint16_t index, const Triangle3D &triangle);
    bool updateTriangle(uint16_t index, float x1, float y1, float z1,
                        float x2, float y2, float z2,
                        float x3, float y3, float z3, uint16_t color = 0x0000, bool wireframe = false);
};