#include "sprite3d.hpp"
#include <string.h>

#ifdef ENGINE_STORAGE_INCLUDE
#include ENGINE_STORAGE_INCLUDE
#endif

#ifdef ENGINE_LOG_INCLUDE
#include ENGINE_LOG_INCLUDE
#endif

// Shade an RGB565 color by a factor (< 1.0 darkens, > 1.0 lightens)
static uint16_t shadeColor565(uint16_t color, float factor)
{
    uint8_t r = (uint8_t)(((color >> 11) & 0x1F) * factor);
    uint8_t g = (uint8_t)(((color >> 5) & 0x3F) * factor);
    uint8_t b = (uint8_t)((color & 0x1F) * factor);
    if (r > 0x1F)
        r = 0x1F;
    if (g > 0x3F)
        g = 0x3F;
    if (b > 0x1F)
        b = 0x1F;
    return ((uint16_t)r << 11) | ((uint16_t)g << 5) | b;
}

Sprite3D::Sprite3D(bool usePsram, bool useStorage) : active(false), position(Vector(0, 0)),
#ifdef ENGINE_USE_PSRAM
                                                     psramAllowed(usePsram),
                                                     psramRetained(false),
#endif
                                                     rotation_y(0), scale_factor(1.0f), depthSortEnabled(false),
                                                     triangle_capacity(0), triangle_count(0), triangles(nullptr),
                                                     triangleUvs(nullptr), uvTriangleCount(0), textureData(nullptr),
                                                     textureShared(false),
                                                     texturePsramAddress(0xFFFFFFFFu), textureWidth(0), textureHeight(0),
                                                     type(SPRITE_CUSTOM),
#ifdef ENGINE_ALLOW_STORAGE_SPRITES
                                                     storageFile(nullptr),
                                                     textureStorageFile(nullptr),
                                                     uvStorageFile(nullptr),
                                                     storageTriangles(false),
                                                     storageTexture(false),
                                                     storageUVs(false),
                                                     storageOwned(false),
                                                     textureStorageOwned(false),
                                                     uvStorageOwned(false),
#endif
                                                     useStorage(useStorage)
{
#ifdef ENGINE_USE_PSRAM
    if (psramAllowed)
    {
        TrianglePSRAM::retain();
        psramRetained = true;
    }
#endif
}

Sprite3D::~Sprite3D()
{
    clearTriangles();
#ifdef ENGINE_USE_PSRAM
    if (psramRetained)
        TrianglePSRAM::release();
#endif
}

bool Sprite3D::addTriangle(const Triangle3D &triangle)
{
#ifdef ENGINE_ALLOW_STORAGE_SPRITES
    if (storageTriangles)
        return false;
#endif
    if (triangle_count >= ENGINE_MAX_TRIANGLES_PER_SPRITE)
        return false;
    if (triangle_count == triangle_capacity && !reserveTriangles(triangle_count + 1))
        return false;
    if (!storeTriangle(triangle_count, triangle))
        return false;
    triangle_count++;
    return true;
}

bool Sprite3D::addTriangle(float x1, float y1, float z1,
                           float x2, float y2, float z2,
                           float x3, float y3, float z3,
                           uint16_t color, bool wireframe)
{
    return addTriangle(Triangle3D(x1, y1, z1, x2, y2, z2, x3, y3, z3,
                                  color, wireframe));
}

bool Sprite3D::bakeTransform()
{
    if (rotation_y == 0.0f && scale_factor == 1.0f)
        return true;

    const float cos_a = cosf(rotation_y);
    const float sin_a = sinf(rotation_y);

    Triangle3D t;
    for (uint16_t i = 0; i < triangle_count; i++)
    {
        if (!loadTriangle(i, t))
            return false;

        t.x1 *= scale_factor;
        t.y1 *= scale_factor;
        t.z1 *= scale_factor;
        t.x2 *= scale_factor;
        t.y2 *= scale_factor;
        t.z2 *= scale_factor;
        t.x3 *= scale_factor;
        t.y3 *= scale_factor;
        t.z3 *= scale_factor;

        float ox = t.x1;
        t.x1 = ox * cos_a - t.z1 * sin_a;
        t.z1 = ox * sin_a + t.z1 * cos_a;
        ox = t.x2;
        t.x2 = ox * cos_a - t.z2 * sin_a;
        t.z2 = ox * sin_a + t.z2 * cos_a;
        ox = t.x3;
        t.x3 = ox * cos_a - t.z3 * sin_a;
        t.z3 = ox * sin_a + t.z3 * cos_a;

        if (!storeTriangle(i, t))
            return false;
    }

    rotation_y = 0.0f;
    scale_factor = 1.0f;
    return true;
}

void Sprite3D::clear()
{
    triangle_count = 0;
#ifdef ENGINE_ALLOW_STORAGE_SPRITES
    if (uvStorageFile && uvStorageOwned)
        storage_file_close(uvStorageFile);
    uvStorageFile = nullptr;
    uvStorageOwned = false;
    storageUVs = false;
#endif
    if (triangleUvs)
        ENGINE_MEM_FREE(triangleUvs);
    triangleUvs = nullptr;
    uvTriangleCount = 0;
}

void Sprite3D::clearTriangles()
{
#ifdef ENGINE_ALLOW_STORAGE_SPRITES
    if (storageFile && storageOwned)
        storage_file_close(storageFile);
    storageFile = nullptr;
    storageOwned = false;
    storageTriangles = false;
    if (textureStorageFile && textureStorageOwned)
        storage_file_close(textureStorageFile);
    textureStorageFile = nullptr;
    textureStorageOwned = false;
    storageTexture = false;
    if (uvStorageFile && uvStorageOwned)
        storage_file_close(uvStorageFile);
    uvStorageFile = nullptr;
    uvStorageOwned = false;
    storageUVs = false;
#endif
    if (triangleUvs)
        ENGINE_MEM_FREE(triangleUvs);
    triangleUvs = nullptr;
    uvTriangleCount = 0;
    if (textureData && !textureShared)
        ENGINE_MEM_FREE(textureData);
    textureData = nullptr;
    textureShared = false;
    texturePsramAddress = 0xFFFFFFFFu;
    textureWidth = 0;
    textureHeight = 0;
#ifdef ENGINE_USE_PSRAM
    if (psramAllowed)
    {
        triangle_count = 0;
        return;
    }
#endif
    if (triangles != nullptr)
        ENGINE_MEM_FREE(triangles);
    triangles = nullptr;
    triangle_capacity = 0;
    triangle_count = 0;
}

bool Sprite3D::createCube(float x, float y, float z, float width, float height, float depth, uint16_t color, bool wireframe)
{
    if (!reserveExtra(8))
        return false;

    float hw = width * 0.5f;
    float hh = height * 0.5f;
    float hd = depth * 0.5f;

    // Render 4 most important faces (skip top and bottom to save triangles)
    // This gives 8 triangles per cube instead of 12

    // Front face (2 triangles)
    if (!addTriangle(Triangle3D(
            x - hw, y - hh, z + hd,
            x + hw, y - hh, z + hd,
            x + hw, y + hh, z + hd, color, wireframe)))
        return false;

    if (!addTriangle(Triangle3D(
            x - hw, y - hh, z + hd,
            x + hw, y + hh, z + hd,
            x - hw, y + hh, z + hd, color, wireframe)))
        return false;

    // Back face (2 triangles)
    if (!addTriangle(Triangle3D(
            x + hw, y - hh, z - hd,
            x - hw, y - hh, z - hd,
            x - hw, y + hh, z - hd, color, wireframe)))
        return false;

    if (!addTriangle(Triangle3D(
            x + hw, y - hh, z - hd,
            x - hw, y + hh, z - hd,
            x + hw, y + hh, z - hd, color, wireframe)))
        return false;

    // Right face (2 triangles)
    if (!addTriangle(Triangle3D(
            x + hw, y - hh, z + hd,
            x + hw, y - hh, z - hd,
            x + hw, y + hh, z - hd, color, wireframe)))
        return false;

    if (!addTriangle(Triangle3D(
            x + hw, y - hh, z + hd,
            x + hw, y + hh, z - hd,
            x + hw, y + hh, z + hd, color, wireframe)))
        return false;

    // Left face (2 triangles)
    if (!addTriangle(Triangle3D(
            x - hw, y - hh, z - hd,
            x - hw, y - hh, z + hd,
            x - hw, y + hh, z + hd, color, wireframe)))
        return false;

    if (!addTriangle(Triangle3D(
            x - hw, y - hh, z - hd,
            x - hw, y + hh, z + hd,
            x - hw, y + hh, z - hd, color, wireframe)))
        return false;

    return true;
}

bool Sprite3D::createCylinder(float x, float y, float z, float radius, float height, uint8_t segments, uint16_t color, bool wireframe)
{
    float hh = height * 0.5f;

    // Limit segments to prevent too many triangles
    if (segments > 6)
        segments = 6;

    if (!reserveExtra((uint16_t)(segments * 2)))
        return false;

    // Only side faces - no caps to save triangles
    for (uint8_t i = 0; i < segments; i++)
    {
        float angle1 = (float)i * 2.0f * M_PI / segments;
        float angle2 = (float)(i + 1) * 2.0f * M_PI / segments;

        float x1 = x + radius * cosf(angle1);
        float z1 = z + radius * sinf(angle1);
        float x2 = x + radius * cosf(angle2);
        float z2 = z + radius * sinf(angle2);

        // Side face triangles only
        if (!addTriangle(Triangle3D(
                x1, y - hh, z1,
                x2, y - hh, z2,
                x2, y + hh, z2, color, wireframe)))
            return false;

        if (!addTriangle(Triangle3D(
                x1, y - hh, z1,
                x2, y + hh, z2,
                x1, y + hh, z1, color, wireframe)))
            return false;
    }

    return true;
}

bool Sprite3D::createHouse(float width, float height, uint16_t color, bool wireframe)
{
    clearTriangles();
    type = SPRITE_HOUSE;

    // cube (8) + triangular prism (8)
    if (!reserveExtra(16))
        return false;

    float wall_height = height * 0.7f;
    float roof_height = height * 0.3f;
    float house_width = width * 1.3f;
    float house_depth = width * 1.1f;

    // House base (cube)
    if (!createCube(0, wall_height / 2, 0, house_width, wall_height, house_depth, color, wireframe))
        return false;

    // Roof (triangular prism)
    return createTriangularPrism(0, wall_height + roof_height / 2, 0, house_width, roof_height, house_depth, shadeColor565(color, 0.6f), wireframe);
}

bool Sprite3D::createHumanoid(float height, uint16_t color, bool wireframe)
{
    clearTriangles();
    type = SPRITE_HUMANOID;

    // head sphere (8) + torso (8) + 2 arms (16) + 2 legs (16)
    if (!reserveExtra(48))
        return false;

    float head_radius = height * 0.12f;
    float torso_width = height * 0.20f;
    float torso_height = height * 0.35f;
    float leg_height = height * 0.45f;
    float arm_length = height * 0.25f;

    // Head (sphere) - positioned at top
    if (!createSphere(0, height - head_radius, 0, head_radius, 4, shadeColor565(color, 1.25f), wireframe))
        return false;

    // Torso - positioned in middle, wider and deeper
    if (!createCube(0, leg_height + torso_height / 2, 0, torso_width, torso_height, torso_width * 0.8f, color, wireframe))
        return false;

    // Arms - positioned at shoulder level
    float arm_width = torso_width * 0.35f;
    float arm_y = leg_height + torso_height - arm_length / 2;
    const uint16_t arm_color = shadeColor565(color, 0.75f);
    if (!createCube(-torso_width * 0.8f, arm_y, 0, arm_width, arm_length, arm_width, arm_color, wireframe))
        return false;
    if (!createCube(torso_width * 0.8f, arm_y, 0, arm_width, arm_length, arm_width, arm_color, wireframe))
        return false;

    // Legs - positioned so their bottoms touch ground (y=0)
    float leg_width = torso_width * 0.45f;
    const uint16_t leg_color = shadeColor565(color, 0.55f);
    if (!createCube(-leg_width * 0.7f, leg_height / 2, 0, leg_width, leg_height, leg_width, leg_color, wireframe))
        return false;
    if (!createCube(leg_width * 0.7f, leg_height / 2, 0, leg_width, leg_height, leg_width, leg_color, wireframe))
        return false;

    return true;
}

bool Sprite3D::createPillar(float height, float radius, uint16_t color, bool wireframe)
{
    clearTriangles();
    type = SPRITE_PILLAR;

    // main cylinder (12) + base (8) + top (8)
    if (!reserveExtra(28))
        return false;

    float pillar_radius = radius * 1.5f;

    // Main cylinder - 6 segments = 12 triangles
    if (!createCylinder(0, height / 2, 0, pillar_radius, height, 6, color, wireframe))
        return false;

    // Base - 4 segments = 8 triangles
    if (!createCylinder(0, pillar_radius * 0.4f, 0, pillar_radius * 1.4f, pillar_radius * 0.8f, 4, color, wireframe))
        return false;

    // Top - 4 segments = 8 triangles
    return createCylinder(0, height - pillar_radius * 0.4f, 0, pillar_radius * 1.4f, pillar_radius * 0.8f, 4, color, wireframe);
}

bool Sprite3D::createSphere(float x, float y, float z, float radius, uint8_t segments, uint16_t color, bool wireframe)
{
    // limit segments for sphere to prevent triangle explosion
    if (segments > 4)
        segments = 4;

    // at most 8 triangles with segments clamped to 4
    if (!reserveExtra(8))
        return false;

    for (uint8_t lat = 0; lat < segments / 2; lat++)
    {
        float theta1 = (float)lat * M_PI / (segments / 2);
        float theta2 = (float)(lat + 1) * M_PI / (segments / 2);

        for (uint8_t lon = 0; lon < segments; lon++)
        {
            float phi1 = (float)lon * 2.0f * M_PI / segments;
            float phi2 = (float)(lon + 1) * 2.0f * M_PI / segments;

            // Calculate vertices
            float x1 = x + radius * sinf(theta1) * cosf(phi1);
            float y1 = y + radius * cosf(theta1);
            float z1 = z + radius * sinf(theta1) * sinf(phi1);
            //
            float x2 = x + radius * sinf(theta1) * cosf(phi2);
            float y2 = y + radius * cosf(theta1);
            float z2 = z + radius * sinf(theta1) * sinf(phi2);
            //
            float x3 = x + radius * sinf(theta2) * cosf(phi1);
            float y3 = y + radius * cosf(theta2);
            float z3 = z + radius * sinf(theta2) * sinf(phi1);
            //
            float x4 = x + radius * sinf(theta2) * cosf(phi2);
            float y4 = y + radius * cosf(theta2);
            float z4 = z + radius * sinf(theta2) * sinf(phi2);

            // Add triangles
            if (lat > 0)
            {
                if (!addTriangle(Triangle3D(x1, y1, z1, x2, y2, z2, x3, y3, z3, color, wireframe)))
                    return false;
            }
            if (lat < segments / 2 - 1)
            {
                if (!addTriangle(Triangle3D(x2, y2, z2, x4, y4, z4, x3, y3, z3, color, wireframe)))
                    return false;
            }
        }
    }
    return true;
}

bool Sprite3D::createTree(float height, uint16_t color, bool wireframe)
{
    clearTriangles();
    type = SPRITE_TREE;

    // trunk cube (8) + crown cube (8)
    if (!reserveExtra(16))
        return false;

    float trunk_width = height * 0.18f;
    float trunk_height = height * 0.4f;
    float crown_width = height * 0.65f;
    float crown_height = height * 0.6f;

    // Trunk (simple cube) - positioned so bottom touches ground (y=0) - brown
    if (!createCube(0, trunk_height / 2, 0, trunk_width, trunk_height, trunk_width, 0x9A60, wireframe))
        return false;

    // Crown (simple cube representing foliage) - positioned on top of trunk
    return createCube(0, trunk_height + crown_height / 2, 0, crown_width, crown_height, crown_width, color, wireframe);
}

bool Sprite3D::createTriangularPrism(float x, float y, float z, float width, float height, float depth, uint16_t color, bool wireframe)
{
    if (!reserveExtra(8))
        return false;

    float hw = width * 0.5f;
    float hh = height * 0.5f;
    float hd = depth * 0.5f;

    // Front triangle
    if (!addTriangle(Triangle3D(
            x - hw, y - hh, z + hd,
            x + hw, y - hh, z + hd,
            x, y + hh, z + hd, color, wireframe)))
        return false;

    // Back triangle
    if (!addTriangle(Triangle3D(
            x + hw, y - hh, z - hd,
            x - hw, y - hh, z - hd,
            x, y + hh, z - hd, color, wireframe)))
        return false;

    // Bottom face
    if (!addTriangle(Triangle3D(
            x - hw, y - hh, z - hd,
            x + hw, y - hh, z - hd,
            x + hw, y - hh, z + hd, color, wireframe)))
        return false;
    if (!addTriangle(Triangle3D(
            x - hw, y - hh, z - hd,
            x + hw, y - hh, z + hd,
            x - hw, y - hh, z + hd, color, wireframe)))
        return false;

    // Side faces
    if (!addTriangle(Triangle3D(
            x - hw, y - hh, z + hd,
            x, y + hh, z + hd,
            x, y + hh, z - hd, color, wireframe)))
        return false;
    if (!addTriangle(Triangle3D(
            x - hw, y - hh, z + hd,
            x, y + hh, z - hd,
            x - hw, y - hh, z - hd, color, wireframe)))
        return false;

    if (!addTriangle(Triangle3D(
            x, y + hh, z + hd,
            x + hw, y - hh, z + hd,
            x + hw, y - hh, z - hd, color, wireframe)))
        return false;
    if (!addTriangle(Triangle3D(
            x, y + hh, z + hd,
            x + hw, y - hh, z - hd,
            x, y + hh, z - hd, color, wireframe)))
        return false;

    return true;
}

bool Sprite3D::createWall(float x, float y, float z, float width, float height, float depth, uint16_t color, bool wireframe)
{
    if (!reserveExtra(12))
        return false;

    // Wall segment using raw triangles, offset by (x, y, z)
    const float hw = width / 2, hh = height / 2, hd = depth / 2;
    // Front face
    if (!addTriangle(Triangle3D(x - hw, y - hh, z + hd, x + hw, y - hh, z + hd, x + hw, y + hh, z + hd, color, wireframe)))
        return false;
    if (!addTriangle(Triangle3D(x - hw, y - hh, z + hd, x + hw, y + hh, z + hd, x - hw, y + hh, z + hd, color, wireframe)))
        return false;
    // Back face
    if (!addTriangle(Triangle3D(x + hw, y - hh, z - hd, x - hw, y - hh, z - hd, x - hw, y + hh, z - hd, color, wireframe)))
        return false;
    if (!addTriangle(Triangle3D(x + hw, y - hh, z - hd, x - hw, y + hh, z - hd, x + hw, y + hh, z - hd, color, wireframe)))
        return false;
    // Left, right, top caps
    if (!addTriangle(Triangle3D(x - hw, y - hh, z - hd, x - hw, y - hh, z + hd, x - hw, y + hh, z + hd, color, wireframe)))
        return false;
    if (!addTriangle(Triangle3D(x - hw, y - hh, z - hd, x - hw, y + hh, z + hd, x - hw, y + hh, z - hd, color, wireframe)))
        return false;
    if (!addTriangle(Triangle3D(x + hw, y - hh, z + hd, x + hw, y - hh, z - hd, x + hw, y + hh, z - hd, color, wireframe)))
        return false;
    if (!addTriangle(Triangle3D(x + hw, y - hh, z + hd, x + hw, y + hh, z - hd, x + hw, y + hh, z + hd, color, wireframe)))
        return false;
    if (!addTriangle(Triangle3D(x - hw, y + hh, z + hd, x + hw, y + hh, z + hd, x + hw, y + hh, z - hd, color, wireframe)))
        return false;
    if (!addTriangle(Triangle3D(x - hw, y + hh, z + hd, x + hw, y + hh, z - hd, x - hw, y + hh, z - hd, color, wireframe)))
        return false;
    return true;
}

bool Sprite3D::fromPath(const char *path, bool wireframe)
{
#if defined(ENGINE_STORAGE_SIZE) && defined(ENGINE_STORAGE_FILE_SEEK) && defined(ENGINE_STORAGE_READ_FILE_CHUNK)
    if (!path || path[0] == '\0')
        return false;
#ifdef ENGINE_USE_PSRAM
    const bool primary_psram = psramAllowed;
#else
    const bool primary_psram = false;
#endif
    clearTriangles();
    const size_t file_size = ENGINE_STORAGE_SIZE(path);
    if (file_size == 0)
    {
        ENGINE_LOG_INFO("Sprite3D::fromPath failed to read triangle data from path: %s\n", path);
        return false;
    }
    uint16_t count = (uint16_t)(file_size / sizeof(Triangle3D));
    if (count > ENGINE_MAX_TRIANGLES_PER_SPRITE)
        count = ENGINE_MAX_TRIANGLES_PER_SPRITE;
    if (count == 0)
        return false;
    StorageFile *file = storageFile;
    const bool local_file = (file == nullptr);
    if (local_file)
    {
        file = storage_file_open(path, 2048, nullptr, nullptr);
        if (!file)
            return false;
    }
    if (!file->buffer)
    {
        if (local_file)
            storage_file_close(file);
        return false;
    }
    bool reserved = reserveTriangles(count);
    if (!reserved && !primary_psram)
    {
#ifdef ENGINE_USE_PSRAM
        psramAllowed = true;
        reserved = reserveTriangles(count);
        if (!reserved)
            psramAllowed = false;
#endif
    }
    if (!reserved)
    {
#ifdef ENGINE_ALLOW_STORAGE_SPRITES
        if (!useStorage && !primary_psram)
        {
            if (local_file)
                storage_file_close(file);
            return false;
        }
        if (local_file)
        {
            storageFile = file;
            storageOwned = true;
        }
        storageTriangles = true;
        triangle_count = count;
        triangle_capacity = count;
        return true;
#else
        if (local_file)
            storage_file_close(file);
        return false;
#endif
    }
    triangle_count = count;
    uint16_t done = 0;
    while (done < count)
    {
        uint16_t chunk_count = (uint16_t)(2048 / sizeof(Triangle3D));
        if (chunk_count > count - done)
            chunk_count = count - done;
        const size_t chunk_bytes = static_cast<size_t>(chunk_count) * sizeof(Triangle3D);
        const size_t bytes = storage_file_read(file, static_cast<size_t>(done) * sizeof(Triangle3D), chunk_bytes);
        if (bytes != chunk_bytes)
        {
            if (local_file)
                storage_file_close(file);
            clearTriangles();
            return false;
        }
        const Triangle3D *chunk = static_cast<const Triangle3D *>(file->buffer);
        for (uint16_t i = 0; i < chunk_count; i++)
        {
            Triangle3D tri = chunk[i];
            tri.wireframe = wireframe;
            if (!storeTriangle((uint16_t)(done + i), tri))
            {
                if (local_file)
                    storage_file_close(file);
                clearTriangles();
                return false;
            }
        }
        done += chunk_count;
    }
    if (local_file)
        storage_file_close(file);
    return true;
#elif defined(ENGINE_STORAGE_READ)
    clearTriangles();

    size_t file_size = ENGINE_STORAGE_SIZE(path);
    if (file_size == 0)
    {
        ENGINE_LOG_INFO("Sprite3D::fromPath failed to read triangle data from path: %s\n", path);
        return false;
    }

    uint16_t max_triangles = file_size / sizeof(Triangle3D);
    if (max_triangles > ENGINE_MAX_TRIANGLES_PER_SPRITE)
    {
        max_triangles = ENGINE_MAX_TRIANGLES_PER_SPRITE;
    }

    Triangle3D *buf = (Triangle3D *)ENGINE_MEM_MALLOC(max_triangles * sizeof(Triangle3D));
    if (!buf)
    {
        ENGINE_LOG_INFO("Sprite3D::fromPath failed to allocate memory for %u triangles\n", max_triangles);
        return false;
    }

    size_t bytes = ENGINE_STORAGE_READ(path, buf, max_triangles * sizeof(Triangle3D));
    if (bytes == 0)
    {
        ENGINE_MEM_FREE(buf);
        ENGINE_LOG_INFO("Sprite3D::fromPath failed to read triangle data from path: %s\n", path);
        return false;
    }

    uint16_t count = bytes / sizeof(Triangle3D);

    if (!reserveExtra(count))
    {
        ENGINE_MEM_FREE(buf);
        ENGINE_LOG_INFO("Sprite3D::fromPath failed to reserve memory for %u triangles\n", count);
        return false;
    }

    for (uint16_t i = 0; i < count; i++)
    {
        buf[i].wireframe = wireframe;
        if (!addTriangle(buf[i]))
        {
            ENGINE_MEM_FREE(buf);
            return false;
        }
    }
    ENGINE_MEM_FREE(buf);
    return true;
#else
    return false;
#endif
}

bool Sprite3D::fromUVPath(const char *path)
{
#if defined(ENGINE_STORAGE_SIZE) && defined(ENGINE_STORAGE_FILE_SEEK) && defined(ENGINE_STORAGE_READ_FILE_CHUNK)
    if (!path || path[0] == '\0' || triangle_count == 0)
        return false;
#ifdef ENGINE_ALLOW_STORAGE_SPRITES
#ifdef ENGINE_USE_PSRAM
    const bool primary_psram = psramAllowed;
#else
    const bool primary_psram = false;
#endif
    if (uvStorageFile && uvStorageOwned)
        storage_file_close(uvStorageFile);
    uvStorageFile = nullptr;
    uvStorageOwned = false;
    storageUVs = false;
#endif
    const size_t uv_size = static_cast<size_t>(triangle_count) * 6 * sizeof(float);
    if (ENGINE_STORAGE_SIZE(path) != uv_size)
        return false;
    StorageFile *file = storage_file_open(path, 2048, nullptr, nullptr);
    if (!file || !file->buffer)
    {
        if (file)
            storage_file_close(file);
        return false;
    }
    float *new_uvs = static_cast<float *>(ENGINE_MEM_MALLOC(uv_size));
    if (!new_uvs)
    {
#ifdef ENGINE_ALLOW_STORAGE_SPRITES
        if (!useStorage && !primary_psram)
        {
            storage_file_close(file);
            return false;
        }
        if (triangleUvs)
            ENGINE_MEM_FREE(triangleUvs);
        triangleUvs = nullptr;
        uvStorageFile = file;
        uvStorageOwned = true;
        storageUVs = true;
        uvTriangleCount = triangle_count;
        return true;
#else
        storage_file_close(file);
        return false;
#endif
    }
    size_t offset = 0;
    while (offset < uv_size)
    {
        size_t chunk = 2048;
        if (chunk > uv_size - offset)
            chunk = uv_size - offset;
        const size_t bytes = storage_file_read(file, offset, chunk);
        if (bytes != chunk)
        {
            ENGINE_MEM_FREE(new_uvs);
            storage_file_close(file);
            return false;
        }
        memcpy(new_uvs + offset / sizeof(float), file->buffer, bytes);
        offset += bytes;
    }
    storage_file_close(file);
    if (triangleUvs)
        ENGINE_MEM_FREE(triangleUvs);
    triangleUvs = new_uvs;
    uvTriangleCount = triangle_count;
    return true;
#elif defined(ENGINE_STORAGE_READ)
    if (!path || path[0] == '\0' || triangle_count == 0)
        return false;

    const size_t uv_size = static_cast<size_t>(triangle_count) * 6 * sizeof(float);
    if (ENGINE_STORAGE_SIZE(path) != uv_size)
        return false;

    float *new_uvs = static_cast<float *>(ENGINE_MEM_MALLOC(uv_size));
    if (!new_uvs)
        return false;
    if (ENGINE_STORAGE_READ(path, new_uvs, uv_size) != uv_size)
    {
        ENGINE_MEM_FREE(new_uvs);
        return false;
    }

    if (triangleUvs)
        ENGINE_MEM_FREE(triangleUvs);
    triangleUvs = new_uvs;
    uvTriangleCount = triangle_count;
    return true;
#else
    (void)path;
    return false;
#endif
}

bool Sprite3D::fromTexturePath(const char *path, uint16_t width, uint16_t height)
{
#if defined(ENGINE_STORAGE_SIZE) && defined(ENGINE_STORAGE_FILE_SEEK) && defined(ENGINE_STORAGE_READ_FILE_CHUNK)
    if (!path || path[0] == '\0' || width == 0 || height == 0)
        return false;
#ifdef ENGINE_USE_PSRAM
    const bool primary_psram = psramAllowed;
#else
    const bool primary_psram = false;
#endif
    const size_t pixel_count = static_cast<size_t>(width) * height;
    if (pixel_count > static_cast<size_t>(-1) / sizeof(uint16_t))
        return false;
    const size_t texture_size = pixel_count * sizeof(uint16_t);
#ifdef ENGINE_USE_PSRAM
    if (psramAllowed && texture_size > 0xFFFFFFFFu)
        return false;
#endif
    if (ENGINE_STORAGE_SIZE(path) != texture_size)
        return false;
    StorageFile *file = storage_file_open(path, 2048, nullptr, nullptr);
    if (!file || !file->buffer)
    {
        if (file)
            storage_file_close(file);
        return false;
    }
#ifdef ENGINE_USE_PSRAM
    uint32_t address = TrianglePSRAM::INVALID;
    if (primary_psram)
        address = TrianglePSRAM::reserveBytes(static_cast<uint32_t>(texture_size));
#else
    const uint32_t address = 0xFFFFFFFFu;
#endif
    if (address == 0xFFFFFFFFu && !primary_psram)
    {
        uint16_t *new_texture = static_cast<uint16_t *>(ENGINE_MEM_MALLOC(texture_size));
        if (!new_texture)
        {
#ifdef ENGINE_USE_PSRAM
            psramAllowed = true;
            address = TrianglePSRAM::reserveBytes(static_cast<uint32_t>(texture_size));
            if (address == 0xFFFFFFFFu)
                psramAllowed = false;
#endif
        }
        else
        {
            size_t offset = 0;
            bool ok = true;
            while (offset < texture_size)
            {
                size_t chunk = 2048;
                if (chunk > texture_size - offset)
                    chunk = texture_size - offset;
                const size_t bytes = storage_file_read(file, offset, chunk);
                if (bytes != chunk)
                {
                    ok = false;
                    break;
                }
                memcpy(new_texture + offset / sizeof(uint16_t), file->buffer, bytes);
                offset += bytes;
            }
            if (!ok)
            {
                ENGINE_MEM_FREE(new_texture);
                storage_file_close(file);
                return false;
            }
            storage_file_close(file);
            if (textureData && !textureShared)
                ENGINE_MEM_FREE(textureData);
            textureData = new_texture;
            textureShared = false;
            texturePsramAddress = 0xFFFFFFFFu;
            textureWidth = width;
            textureHeight = height;
            return true;
        }
    }
#ifdef ENGINE_USE_PSRAM
    if (address != 0xFFFFFFFFu)
    {
        size_t offset = 0;
        while (offset < texture_size)
        {
            size_t chunk = 2048;
            if (chunk > texture_size - offset)
                chunk = texture_size - offset;
            const size_t bytes = storage_file_read(file, offset, chunk);
            if (bytes != chunk)
            {
                storage_file_close(file);
                return false;
            }
            ENGINE_PSRAM_WRITE(address + offset, file->buffer, bytes);
            offset += bytes;
        }
        storage_file_close(file);
        if (textureData && !textureShared)
            ENGINE_MEM_FREE(textureData);
        textureData = nullptr;
        textureShared = false;
        texturePsramAddress = address;
        textureWidth = width;
        textureHeight = height;
#ifdef ENGINE_USE_PSRAM
        if (!psramRetained)
        {
            TrianglePSRAM::retain();
            psramRetained = true;
        }
#endif
        return true;
    }
#endif
#ifdef ENGINE_ALLOW_STORAGE_SPRITES
    if (!useStorage && !primary_psram)
    {
        storage_file_close(file);
        return false;
    }
    if (textureStorageFile && textureStorageOwned)
        storage_file_close(textureStorageFile);
    if (textureData && !textureShared)
        ENGINE_MEM_FREE(textureData);
    textureData = nullptr;
    textureShared = false;
    textureStorageFile = file;
    textureStorageOwned = true;
    storageTexture = true;
    texturePsramAddress = 0xFFFFFFFFu;
    textureWidth = width;
    textureHeight = height;
    return true;
#else
    storage_file_close(file);
    return false;
#endif
#elif defined(ENGINE_STORAGE_READ)
    if (!path || path[0] == '\0' || width == 0 || height == 0)
        return false;

    const size_t pixel_count = static_cast<size_t>(width) * height;
    if (pixel_count > static_cast<size_t>(-1) / sizeof(uint16_t))
        return false;
    const size_t texture_size = pixel_count * sizeof(uint16_t);
#ifdef ENGINE_USE_PSRAM
    if (psramAllowed && texture_size > 0xFFFFFFFFu)
        return false;
#endif
    if (ENGINE_STORAGE_SIZE(path) != texture_size)
        return false;

    uint16_t *new_texture = static_cast<uint16_t *>(ENGINE_MEM_MALLOC(texture_size));
    if (!new_texture)
        return false;
    if (ENGINE_STORAGE_READ(path, new_texture, texture_size) != texture_size)
    {
        ENGINE_MEM_FREE(new_texture);
        return false;
    }

#ifdef ENGINE_USE_PSRAM
    if (psramAllowed)
    {
        const uint32_t address = TrianglePSRAM::reserveBytes(static_cast<uint32_t>(texture_size));
        if (address == TrianglePSRAM::INVALID)
        {
            ENGINE_MEM_FREE(new_texture);
            return false;
        }
        ENGINE_PSRAM_WRITE(address, new_texture, texture_size);
        ENGINE_MEM_FREE(new_texture);
        if (textureData && !textureShared)
            ENGINE_MEM_FREE(textureData);
        textureData = nullptr;
        textureShared = false;
        texturePsramAddress = address;
        textureWidth = width;
        textureHeight = height;
        if (!psramRetained)
        {
            TrianglePSRAM::retain();
            psramRetained = true;
        }
        return true;
    }
#endif

    if (textureData && !textureShared)
        ENGINE_MEM_FREE(textureData);
    textureData = new_texture;
    textureShared = false;
    texturePsramAddress = 0xFFFFFFFFu;
    textureWidth = width;
    textureHeight = height;
    return true;
#else
    (void)path;
    (void)width;
    (void)height;
    return false;
#endif
}

bool Sprite3D::shareTexture(const Sprite3D *source)
{
    if (!source || !source->hasTexture())
        return false;
#ifdef ENGINE_ALLOW_STORAGE_SPRITES
    if (source->storageTexture && source->textureStorageFile)
    {
        if (textureStorageFile && textureStorageOwned)
            storage_file_close(textureStorageFile);
        if (textureData && !textureShared)
            ENGINE_MEM_FREE(textureData);
        textureData = nullptr;
        textureShared = false;
        textureStorageFile = source->textureStorageFile;
        textureStorageOwned = false;
        storageTexture = true;
        texturePsramAddress = 0xFFFFFFFFu;
        textureWidth = source->textureWidth;
        textureHeight = source->textureHeight;
        return true;
    }
#endif

    const uint16_t *pixels = nullptr;
    uint16_t width = 0;
    uint16_t height = 0;
    source->getTexture(pixels, width, height);
    if (textureData && !textureShared)
        ENGINE_MEM_FREE(textureData);
    textureData = const_cast<uint16_t *>(pixels);
    textureShared = true;
    texturePsramAddress = pixels ? 0xFFFFFFFFu : source->getTexturePsramAddress();
    textureWidth = width;
    textureHeight = height;
#ifdef ENGINE_USE_PSRAM
    if (!pixels && !psramRetained)
    {
        TrianglePSRAM::retain();
        psramRetained = true;
    }
#endif
    return true;
}

bool Sprite3D::getTriangleUVs(uint16_t index, float uv[6]) const
{
    if (!uv || index >= uvTriangleCount || uvTriangleCount != triangle_count)
        return false;
#ifdef ENGINE_ALLOW_STORAGE_SPRITES
    if (storageUVs)
    {
        if (!uvStorageFile || !uvStorageFile->buffer)
            return false;
        const size_t bytes = storage_file_read(uvStorageFile, static_cast<size_t>(index) * 6 * sizeof(float), 6 * sizeof(float));
        if (bytes != 6 * sizeof(float))
            return false;
        const float *source = static_cast<const float *>(uvStorageFile->buffer);
        if (source[0] < 0.0f || source[2] < 0.0f || source[4] < 0.0f)
            return false;
        memcpy(uv, source, 6 * sizeof(float));
        return true;
    }
#endif
    if (!triangleUvs)
        return false;

    const float *source = triangleUvs + static_cast<size_t>(index) * 6;
    if (source[0] < 0.0f || source[2] < 0.0f || source[4] < 0.0f)
        return false;
    memcpy(uv, source, 6 * sizeof(float));
    return true;
}

bool Sprite3D::getTexture(const uint16_t *&pixels, uint16_t &width, uint16_t &height) const
{
    pixels = nullptr;
    width = 0;
    height = 0;
    if (!hasTexture())
        return false;

    pixels = textureData;
    width = textureWidth;
    height = textureHeight;
    return true;
}

bool Sprite3D::getTexture(void *buffer, size_t buffer_size) const
{
    if (!hasTexture() || !buffer)
        return false;

    const size_t pixel_count = static_cast<size_t>(textureWidth) * textureHeight;
    if (pixel_count > static_cast<size_t>(-1) / sizeof(uint16_t))
        return false;
    const size_t texture_size = pixel_count * sizeof(uint16_t);
    if (texture_size > buffer_size)
        return false;
#ifdef ENGINE_ALLOW_STORAGE_SPRITES
    if (storageTexture && textureStorageFile)
    {
        if (!textureStorageFile->buffer)
            return false;
        size_t offset = 0;
        while (offset < texture_size)
        {
            size_t chunk = textureStorageFile->size ? textureStorageFile->size : 2048;
            if (chunk > texture_size - offset)
                chunk = texture_size - offset;
            const size_t bytes = storage_file_read(textureStorageFile, offset, chunk);
            if (bytes != chunk)
                return false;
            memcpy(static_cast<uint8_t *>(buffer) + offset, textureStorageFile->buffer, bytes);
            offset += bytes;
        }
        return true;
    }
#endif
    if (textureData)
    {
        memcpy(buffer, textureData, texture_size);
        return true;
    }
#ifdef ENGINE_USE_PSRAM
    if (texturePsramAddress != 0xFFFFFFFFu)
    {
        ENGINE_PSRAM_READ(texturePsramAddress, buffer, texture_size);
        return true;
    }
#endif
    return false;
}

bool Sprite3D::getTriangle(uint16_t index, Triangle3D &out) const
{
    if (index >= triangle_count)
        return false;
    return loadTriangle(index, out);
}

bool Sprite3D::getTriangle(uint16_t index, float &x1, float &y1, float &z1,
                           float &x2, float &y2, float &z2,
                           float &x3, float &y3, float &z3, uint16_t &color, bool &wireframe) const
{
    Triangle3D tri;
    if (!getTriangle(index, tri))
        return false;
    x1 = tri.x1;
    y1 = tri.y1;
    z1 = tri.z1;
    x2 = tri.x2;
    y2 = tri.y2;
    z2 = tri.z2;
    x3 = tri.x3;
    y3 = tri.y3;
    z3 = tri.z3;
    color = tri.color;
    wireframe = tri.wireframe;
    return true;
}

bool Sprite3D::getWorldTriangle(uint16_t index, Triangle3D &out) const
{
    return getWorldTriangles(index, &out, 1);
}

bool Sprite3D::getWorldTriangles(uint16_t first, Triangle3D *out, uint16_t count) const
{
    if (!out || first >= triangle_count || count == 0 || count > triangle_count - first)
        return false;

    const size_t bytes = static_cast<size_t>(count) * sizeof(Triangle3D);
    bool loaded = false;
#ifdef ENGINE_ALLOW_STORAGE_SPRITES
    if (storageTriangles)
    {
        if (!storageFile)
            return false;
        for (uint16_t i = 0; i < count; i++)
        {
            if (!loadTriangle((uint16_t)(first + i), out[i]))
                return false;
        }
        loaded = true;
    }
#endif
    if (!loaded)
    {
#ifdef ENGINE_USE_PSRAM
        if (psramAllowed)
        {
            if (!psramTriangles.isValid())
                return false;
            ENGINE_PSRAM_READ(psramTriangles.at(first).getAddress(), out, bytes);
        }
        else
#endif
        {
            if (!triangles)
                return false;
            memcpy(out, triangles + first, bytes);
        }
    }

    if (rotation_y == 0.0f && scale_factor == 1.0f)
    {
        for (uint16_t i = 0; i < count; ++i)
        {
            Triangle3D &t = out[i];
            t.x1 += position.x;
            t.y1 += position.z;
            t.z1 += position.y;
            t.x2 += position.x;
            t.y2 += position.z;
            t.z2 += position.y;
            t.x3 += position.x;
            t.y3 += position.z;
            t.z3 += position.y;
        }
        return true;
    }

    const float cos_a = cosf(rotation_y);
    const float sin_a = sinf(rotation_y);
    for (uint16_t i = 0; i < count; ++i)
    {
        Triangle3D &t = out[i];
        transformVertex(t.x1, t.y1, t.z1, cos_a, sin_a, t.x1, t.y1, t.z1);
        transformVertex(t.x2, t.y2, t.z2, cos_a, sin_a, t.x2, t.y2, t.z2);
        transformVertex(t.x3, t.y3, t.z3, cos_a, sin_a, t.x3, t.y3, t.z3);
    }
    return true;
}

bool Sprite3D::getTransformedTriangle(uint16_t index, const Vector &camera_pos, Triangle3D &out, float camera_height) const
{
    if (!getWorldTriangle(index, out))
        return false;

    bool isSet = false;

    // Back-face culling: check if triangle faces the camera
    {
        // Calculate triangle normal using cross product of two edge vectors
        const float e1x = out.x2 - out.x1;
        const float e1y = out.y2 - out.y1;
        const float e1z = out.z2 - out.z1;
        const float e2x = out.x3 - out.x1;
        const float e2y = out.y3 - out.y1;
        const float e2z = out.z3 - out.z1;

        // Cross product: normal = e1 × e2
        const float nx = e1y * e2z - e1z * e2y;
        const float ny = e1z * e2x - e1x * e2z;
        const float nz = e1x * e2y - e1y * e2x;

        // Vector from triangle center to camera
        const float cx = (out.x1 + out.x2 + out.x3) * (1.0f / 3.0f);
        const float cy = (out.y1 + out.y2 + out.y3) * (1.0f / 3.0f);
        const float cz = (out.z1 + out.z2 + out.z3) * (1.0f / 3.0f);

        const float tox = camera_pos.x - cx;
        const float toy = camera_height - cy; // Camera height offset
        const float toz = camera_pos.y - cz;  // camera_pos.y is Z in world space

        // Dot product: if positive, triangle faces camera
        isSet = (nx * tox + ny * toy + nz * toz) > 0.0f;
    }
    return isSet;
}

bool Sprite3D::initializeAsHouse(Vector pos, float width, float height, float rot, uint16_t color, bool wireframe)
{
    position = pos;
    rotation_y = rot;
    clearTriangles();
    type = SPRITE_HOUSE;
    active = true;
    return createHouse(width, height, color, wireframe);
}

bool Sprite3D::initializeAsHumanoid(Vector pos, float height, float rot, uint16_t color, bool wireframe)
{
    position = pos;
    rotation_y = rot;
    clearTriangles();
    type = SPRITE_HUMANOID;
    active = true;
    return createHumanoid(height, color, wireframe);
}

bool Sprite3D::initializeAsPillar(Vector pos, float height, float radius, uint16_t color, bool wireframe)
{
    position = pos;
    rotation_y = 0;
    clearTriangles();
    type = SPRITE_PILLAR;
    active = true;
    return createPillar(height, radius, color, wireframe);
}

bool Sprite3D::initializeAsTree(Vector pos, float height, uint16_t color, bool wireframe)
{
    position = pos;
    rotation_y = 0;
    clearTriangles();
    type = SPRITE_TREE;
    active = true;
    return createTree(height, color, wireframe);
}

bool Sprite3D::loadTriangle(uint16_t index, Triangle3D &out) const
{
#ifdef ENGINE_ALLOW_STORAGE_SPRITES
    if (storageTriangles)
    {
        if (!storageFile || !storageFile->buffer)
            return false;
        const size_t bytes = storage_file_read(storageFile, static_cast<size_t>(index) * sizeof(Triangle3D), sizeof(Triangle3D));
        if (bytes != sizeof(Triangle3D))
            return false;
        memcpy(&out, storageFile->buffer, sizeof(Triangle3D));
        return true;
    }
#endif
#ifdef ENGINE_USE_PSRAM
    if (psramAllowed)
        return psramTriangles.at(index).read(out);
#endif
    if (triangles == nullptr)
        return false;
    out = triangles[index];
    return true;
}

bool Sprite3D::reserveExtra(uint16_t extra)
{
    return reserveTriangles((uint16_t)(triangle_count + extra));
}

void Sprite3D::positionSet(float x, float y, float z)
{
    position.x = x;
    position.y = y;
    position.z = z;
}

bool Sprite3D::reserveTriangles(uint16_t count)
{
#ifdef ENGINE_ALLOW_STORAGE_SPRITES
    if (storageTriangles)
        return false;
#endif
    if (count > ENGINE_MAX_TRIANGLES_PER_SPRITE)
        return false;
    if (count <= triangle_capacity)
        return true;
    uint32_t target = triangle_capacity ? (uint32_t)triangle_capacity * 2 : count;
    if (target > ENGINE_MAX_TRIANGLES_PER_SPRITE)
        target = count;

#ifdef ENGINE_USE_PSRAM
    if (psramAllowed)
    {
        const uint32_t base = TrianglePSRAM::reserve(target);
        if (base == TrianglePSRAM::INVALID)
            return false;
        const TrianglePSRAM replacement(base);
        Triangle3D t;
        for (uint16_t i = 0; i < triangle_count; i++)
        {
            if (!psramTriangles.at(i).read(t) || !replacement.at(i).set(t))
                return false;
        }
        psramTriangles = replacement;
        triangle_capacity = target;
        return true;
    }
#endif
    Triangle3D *replacement = (Triangle3D *)ENGINE_MEM_MALLOC(
        static_cast<size_t>(target) * sizeof(Triangle3D));
    if (!replacement)
        return false;
    if (triangle_count > 0)
        memcpy(replacement, triangles, triangle_count * sizeof(Triangle3D));
    if (triangles)
        ENGINE_MEM_FREE(triangles);
    triangles = replacement;
    triangle_capacity = target;
    return true;
}

void Sprite3D::setWireframe(bool wireframe)
{
    Triangle3D t;
    for (uint16_t i = 0; i < triangle_count; i++)
    {
        if (loadTriangle(i, t))
        {
            t.wireframe = wireframe;
            storeTriangle(i, t);
        }
    }
}

bool Sprite3D::storeTriangle(uint16_t index, const Triangle3D &triangle)
{
#ifdef ENGINE_ALLOW_STORAGE_SPRITES
    if (storageTriangles)
        return false;
#endif
#ifdef ENGINE_USE_PSRAM
    if (psramAllowed)
        return psramTriangles.at(index).set(triangle);
#endif
    if (triangles == nullptr)
        return false;
    triangles[index] = triangle;
    return true;
}

bool Sprite3D::toPath(const char *path) const
{
#ifdef ENGINE_STORAGE_WRITE
    if (triangle_count == 0)
        return false;
    if (triangles != nullptr && triangle_count == ENGINE_MAX_TRIANGLES_PER_SPRITE)
        return ENGINE_STORAGE_WRITE(path, triangles, sizeof(Triangle3D) * triangle_count);
    Triangle3D *buf = ENGINE_MEM_NEW Triangle3D[triangle_count];
    if (!buf)
        return false;
    for (uint16_t i = 0; i < triangle_count; i++)
    {
        if (!loadTriangle(i, buf[i]))
        {
            ENGINE_MEM_DELETE[] buf;
            return false;
        }
    }
    const bool ok = ENGINE_STORAGE_WRITE(path, buf, sizeof(Triangle3D) * triangle_count);
    ENGINE_MEM_DELETE[] buf;
    return ok;
#else
    return false;
#endif
}

#ifdef ENGINE_ALLOW_STORAGE_SPRITES
bool Sprite3D::setStorageFile(StorageFile *file)
{
    if (storageFile && storageOwned)
        storage_file_close(storageFile);
    storageFile = file;
    storageOwned = false;
    storageTriangles = false;
    return true;
}

bool Sprite3D::openStorage(const char *path, size_t buffer_size, void *buffer, void *handle)
{
    if (storageFile && storageOwned)
        storage_file_close(storageFile);
    storageFile = nullptr;
    storageOwned = false;
    storageTriangles = false;
    StorageFile *file = storage_file_open(path, buffer_size, buffer, handle);
    if (!file)
        return false;
    storageFile = file;
    storageOwned = true;
    return true;
}

bool Sprite3D::shareStorageFile(const Sprite3D *source)
{
    if (!source || !source->storageFile)
        return false;
    if (source->storageFile == storageFile)
        return true;
    return setStorageFile(source->storageFile);
}
#endif

void Sprite3D::transformVertex(float x, float y, float z, float cos_a, float sin_a,
                               float &out_x, float &out_y, float &out_z) const
{
    x *= scale_factor;
    y *= scale_factor;
    z *= scale_factor;
    const float original_x = x;
    x = original_x * cos_a - z * sin_a;
    z = original_x * sin_a + z * cos_a;
    out_x = x + position.x;
    out_y = y + position.z;
    out_z = z + position.y;
}

bool Sprite3D::updateTriangle(uint16_t index, const Triangle3D &triangle)
{
    if (index >= triangle_count)
        return false;
    return storeTriangle(index, triangle);
}

bool Sprite3D::updateTriangle(uint16_t index, float x1, float y1, float z1,
                              float x2, float y2, float z2,
                              float x3, float y3, float z3, uint16_t color, bool wireframe)
{
    if (index >= triangle_count)
        return false;
    return storeTriangle(index, Triangle3D(x1, y1, z1, x2, y2, z2, x3, y3, z3, color, wireframe));
}