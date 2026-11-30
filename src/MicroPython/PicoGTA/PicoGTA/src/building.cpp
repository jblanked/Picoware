#include "building.hpp"
#include "general.hpp"
#include "pico-game-engine/engine/game.hpp"
#include "pico-game-engine/engine/level.hpp"
#include "pico-game-engine/engine/sprite3d.hpp"
#include "pico-game-engine/engine/triangle3d.hpp"
#include <math.h>

static constexpr uint16_t TEXTURE_WIDTH = 128;
static constexpr uint16_t TEXTURE_HEIGHT = 64;
static constexpr float HOUSE_DOOR_HALF_RATIO = 0.20f;
static constexpr float GARAGE_DOOR_HALF_RATIO = 0.40f;
static constexpr float DOOR_HEIGHT = 2.20f;
static constexpr uint16_t OFFICE_BODY_COLOR = 0x7BCF;

Building::Building()
    : Entity("Building", ENTITY_3D_SPRITE, Vector(0.0f, 0.0f),
             Vector(0.0f, 0.0f, 0.0f), nullptr, nullptr, nullptr,
             CallbackEntityGame(), CallbackEntityGame(), CallbackEntityGame(),
             CallbackEntityDrawGame(), collisionCallbackRegistration(),
             false, SPRITE_3D_NONE, 0xFFFF),
      isEnterable(false),
      models(nullptr),
      variant(0),
      facing(0),
      halfDepth(0),
      halfWidth(0),
      height(0),
      isHouse(false),
      type(BUILDING_TYPE_HOUSE)
{
}

Building::Building(float x, float z, float width, float depth, bool isHouse)
    : Building(x, z, width, depth, 0.0f,
               isHouse ? BUILDING_TYPE_HOUSE : BUILDING_TYPE_OFFICE)
{
}

Building::Building(float x, float z, float width, float depth, float height, BuildingType type)
    // Zero size: the engine's pair collision needs a sprite or an offset box,
    // and Landscape::blocked() already handles building collision.
    : Entity("Building", ENTITY_3D_SPRITE, Vector(x, z),
             Vector(x, 0.0f, z),
             nullptr, nullptr, nullptr,
             CallbackEntityGame(), CallbackEntityGame(), CallbackEntityGame(),
             CallbackEntityDrawGame(), collisionCallbackRegistration(),
             false, SPRITE_3D_NONE, 0xFFFF),
      isEnterable(type == BUILDING_TYPE_HOUSE || type == BUILDING_TYPE_GARAGE),
      models(nullptr),
      variant(0),
      facing(0),
      halfDepth(depth * 0.5f),
      halfWidth(width * 0.5f),
      height(height),
      isHouse(type == BUILDING_TYPE_HOUSE),
      type(type)
{
    if (height <= 0.0f)
        this->height = 3.0f;
}

Building::~Building()
{
}

void Building::render(Draw *draw, Game *game)
{
    if (models)
        models->draw(*this, draw, game);
}

const char *Building::getMeshPath(BuildingType type)
{
    switch (type)
    {
    case BUILDING_TYPE_SHOP:
        return ASSETS_FOLDER "/shop.sprite3d";
    case BUILDING_TYPE_OFFICE:
        return ASSETS_FOLDER "/office.sprite3d";
    case BUILDING_TYPE_WAREHOUSE:
        return ASSETS_FOLDER "/warehouse.sprite3d";
    case BUILDING_TYPE_GARAGE:
        return ASSETS_FOLDER "/garage.sprite3d";
    case BUILDING_TYPE_HOUSE:
    default:
        return ASSETS_FOLDER "/house.sprite3d";
    }
}

const char *Building::getUVPath(BuildingType type)
{
    switch (type)
    {
    case BUILDING_TYPE_SHOP:
        return ASSETS_FOLDER "/shop.uv";
    case BUILDING_TYPE_OFFICE:
        return ASSETS_FOLDER "/office.uv";
    case BUILDING_TYPE_WAREHOUSE:
        return ASSETS_FOLDER "/warehouse.uv";
    case BUILDING_TYPE_GARAGE:
        return ASSETS_FOLDER "/garage.uv";
    case BUILDING_TYPE_HOUSE:
    default:
        return ASSETS_FOLDER "/house.uv";
    }
}

const char *Building::getTexturePath(BuildingType type)
{
    switch (type)
    {
    case BUILDING_TYPE_SHOP:
        return ASSETS_FOLDER "/shop.rgb565";
    case BUILDING_TYPE_OFFICE:
        return ASSETS_FOLDER "/office.rgb565";
    case BUILDING_TYPE_WAREHOUSE:
        return ASSETS_FOLDER "/warehouse.rgb565";
    case BUILDING_TYPE_GARAGE:
        return ASSETS_FOLDER "/garage.rgb565";
    case BUILDING_TYPE_HOUSE:
    default:
        return ASSETS_FOLDER "/house.rgb565";
    }
}

BuildingModels::BuildingModels() : level(nullptr)
{
}

BuildingModels::~BuildingModels()
{
    release();
}

void BuildingModels::release()
{
    for (int i = 0; i < TYPE_COUNT; ++i)
    {
        if (models[i].unit)
            ENGINE_MEM_DELETE models[i].unit;
        if (models[i].scratch)
            ENGINE_MEM_DELETE models[i].scratch;
        models[i] = Model();
    }
    level = nullptr;
}

bool BuildingModels::load(Level *level)
{
    if (!level)
        return false;
    this->level = level;
    for (int i = 0; i < TYPE_COUNT; ++i)
    {
        if (models[i].scratch)
            continue;
        if (!loadModel(i))
        {
            release();
            return false;
        }
    }
    return true;
}

bool BuildingModels::loadModel(int index)
{
    const BuildingType type = static_cast<BuildingType>(index);
    Model &model = models[index];

    model.unit = ENGINE_MEM_NEW Sprite3D(false);
    model.scratch = ENGINE_MEM_NEW Sprite3D(false);
    if (!model.unit || !model.scratch ||
        !model.unit->fromPath(Building::getMeshPath(type), false))
        return false;

    const uint16_t count = model.unit->getTriangleCount();
    if (count == 0 || !model.scratch->reserveTriangles(count))
        return false;
    for (uint16_t i = 0; i < count; ++i)
    {
        Triangle3D triangle;
        if (!model.unit->getTriangle(i, triangle))
            return false;
        triangle.wireframe = false;
        if (!model.scratch->addTriangle(triangle))
            return false;
    }

    if (type != BUILDING_TYPE_OFFICE)
    {
        if (!model.scratch->fromUVPath(Building::getUVPath(type)) ||
            !model.scratch->fromTexturePath(Building::getTexturePath(type),
                                            TEXTURE_WIDTH,
                                            TEXTURE_HEIGHT))
            return false;
    }
    model.scratch->setDepthSortEnabled(true);
    model.scratch->setWireframe(false);
    model.scratch->setActive(true);
    return true;
}

// Rewrites the type's scratch sprite to this building's size and color variant
bool BuildingModels::reshape(Model &model, const Building &building)
{
    const uint8_t facing = building.facing & 3;
    // Sideways facings swap the model's frontage and depth so the world footprint is unchanged
    const bool sideways = (facing & 1) != 0;
    const float width = (sideways ? building.halfDepth : building.halfWidth) * 2.0f;
    const float depth = (sideways ? building.halfWidth : building.halfDepth) * 2.0f;
    const float height = building.height;
    const uint8_t variant = building.variant % VARIANT_COUNT;
    if (model.shaped && model.width == width && model.depth == depth &&
        model.height == height && model.variant == variant && model.facing == facing)
        return true;

    const bool isOffice = building.type == BUILDING_TYPE_OFFICE;
    const uint16_t count = model.unit->getTriangleCount();
    for (uint16_t i = 0; i < count; ++i)
    {
        Triangle3D triangle;
        if (!model.unit->getTriangle(i, triangle))
            return false;

        triangle.x1 *= width;
        triangle.x2 *= width;
        triangle.x3 *= width;
        triangle.y1 *= height;
        triangle.y2 *= height;
        triangle.y3 *= height;
        triangle.z1 *= depth;
        triangle.z2 *= depth;
        triangle.z3 *= depth;
        rotateTriangle(triangle, facing);
        if (isOffice)
        {
            if (triangle.color == OFFICE_BODY_COLOR)
                triangle.color = BuildingModels::OFFICE_VARIANT_COLORS[variant];
        }
        else
        {
            triangle.color = BuildingModels::TEXTURE_VARIANT_TINTS[building.type][variant];
        }
        triangle.wireframe = false;
        if (!model.scratch->updateTriangle(i, triangle))
            return false;
    }

    model.shaped = true;
    model.width = width;
    model.depth = depth;
    model.height = height;
    model.variant = variant;
    model.facing = facing;
    return true;
}

// Turns the model's +z front toward +x (1), -z (2) or -x (3); a pure rotation, so winding is kept
void BuildingModels::rotateTriangle(Triangle3D &t, uint8_t facing)
{
    if (facing == 0)
        return;
    float *xs[3] = {&t.x1, &t.x2, &t.x3};
    float *zs[3] = {&t.z1, &t.z2, &t.z3};
    for (int i = 0; i < 3; ++i)
    {
        const float x = *xs[i];
        const float z = *zs[i];
        if (facing == 1)
        {
            *xs[i] = z;
            *zs[i] = -x;
        }
        else if (facing == 2)
        {
            *xs[i] = -x;
            *zs[i] = -z;
        }
        else
        {
            *xs[i] = -z;
            *zs[i] = x;
        }
    }
}

bool BuildingModels::cameraView(Game *game, Vector &position, Vector &direction,
                                float &height) const
{
    Camera *camera = game->getCamera();
    if (!camera)
        return false;

    position = camera->position;
    direction = camera->direction;
    height = camera->height;
    if (camera->perspective != CAMERA_FIRST_PERSON)
        return true;

    for (int i = 0; i < level->getEntityCount(); ++i)
    {
        Entity *candidate = level->getEntity(i);
        if (candidate && candidate->is_player)
        {
            position = candidate->position;
            direction = candidate->direction;
            return true;
        }
    }
    return false;
}

void BuildingModels::draw(const Building &building, Draw *draw, Game *game)
{
    if (!level || !draw || !game || building.type < 0 || building.type >= TYPE_COUNT)
        return;

    Model &model = models[building.type];
    if (!model.scratch || !model.unit)
        return;

    Vector cameraPosition;
    Vector cameraDirection;
    float cameraHeight = 0.0f;
    if (!cameraView(game, cameraPosition, cameraDirection, cameraHeight))
        return;

    const Vector &light = level->getLightDirection();
    const bool drawShadow = level->getShadowColor() != 0 && light.y > 0.01f;
    const Vector minimum(building.position.x - building.halfWidth, 0.0f,
                         building.position.y - building.halfDepth);
    const Vector maximum(building.position.x + building.halfWidth, building.height,
                         building.position.y + building.halfDepth);
    if (!boundsMayBeVisible(minimum, maximum, cameraPosition, cameraDirection,
                            cameraHeight, draw->getDisplaySize(), drawShadow, light))
        return;

    if (!reshape(model, building))
        return;
    model.scratch->positionSet(building.position.x, building.position.y, building.position.z);
    level->render3DSprite(model.scratch, draw, cameraPosition, cameraDirection,
                          cameraHeight, false, drawShadow);
}

bool BuildingModels::boundsMayBeVisible(const Vector &minimum, const Vector &maximum,
                                        const Vector &cameraPosition, const Vector &cameraDirection,
                                        float cameraHeight, const Vector &screen,
                                        bool drawShadow, const Vector &light)
{
    if (screen.x < 1.0f || screen.y < 1.0f)
        return false;

    float minX = minimum.x;
    float maxX = maximum.x;
    float minY = minimum.y;
    float maxY = maximum.y;
    float minZ = minimum.z;
    float maxZ = maximum.z;

    if (drawShadow)
    {
        const float shadowSlopeX = light.x / light.y;
        const float shadowSlopeZ = light.z / light.y;
        const float shadowX0 = -minimum.y * shadowSlopeX;
        const float shadowX1 = -maximum.y * shadowSlopeX;
        const float shadowZ0 = -minimum.y * shadowSlopeZ;
        const float shadowZ1 = -maximum.y * shadowSlopeZ;
        const float shadowMinX = minimum.x + (shadowX0 < shadowX1 ? shadowX0 : shadowX1);
        const float shadowMaxX = maximum.x + (shadowX0 > shadowX1 ? shadowX0 : shadowX1);
        const float shadowMinZ = minimum.z + (shadowZ0 < shadowZ1 ? shadowZ0 : shadowZ1);
        const float shadowMaxZ = maximum.z + (shadowZ0 > shadowZ1 ? shadowZ0 : shadowZ1);
        if (shadowMinX < minX)
            minX = shadowMinX;
        if (shadowMaxX > maxX)
            maxX = shadowMaxX;
        if (shadowMinZ < minZ)
            minZ = shadowMinZ;
        if (shadowMaxZ > maxZ)
            maxZ = shadowMaxZ;
        if (minY > 0.0f)
            minY = 0.0f;
        if (maxY < 0.0f)
            maxY = 0.0f;
    }

    const float centerX = (minX + maxX) * 0.5f - cameraPosition.x;
    const float centerY = (minY + maxY) * 0.5f - cameraHeight;
    const float centerZ = (minZ + maxZ) * 0.5f - cameraPosition.y;
    const float halfX = (maxX - minX) * 0.5f;
    const float halfY = (maxY - minY) * 0.5f;
    const float halfZ = (maxZ - minZ) * 0.5f;
    const float absDirX = cameraDirection.x < 0.0f ? -cameraDirection.x : cameraDirection.x;
    const float absDirY = cameraDirection.y < 0.0f ? -cameraDirection.y : cameraDirection.y;
    const float cameraX = centerX * -cameraDirection.y + centerZ * cameraDirection.x;
    const float cameraZ = centerX * cameraDirection.x + centerZ * cameraDirection.y;
    const float extentX = absDirY * halfX + absDirX * halfZ;
    const float extentZ = absDirX * halfX + absDirY * halfZ;
    const float height = screen.y;
    const float halfWidth = screen.x * 0.5f;
    const float halfHeight = height * 0.5f;
    const float rightExtent = screen.x - 1.0f - halfWidth;
    const float bottomExtent = height - 1.0f - halfHeight;

    return cameraZ + extentZ >= 0.1f &&
           height * (cameraX + extentX) + halfWidth * (cameraZ + extentZ) >= 0.0f &&
           -height * cameraX + rightExtent * cameraZ + height * extentX + rightExtent * extentZ >= 0.0f &&
           -height * centerY + halfHeight * cameraZ + height * halfY + halfHeight * extentZ >= 0.0f &&
           height * centerY + bottomExtent * cameraZ + height * halfY + bottomExtent * extentZ >= 0.0f;
}

CallbackEntityEntityGame Building::collisionCallbackRegistration()
{
    CallbackEntityEntityGame callback;
    callback.fn = &Building::collisionCallback;
    callback.ctx = nullptr;
    return callback;
}

void Building::collisionCallback(Entity *buildingEntity, Entity *other,
                                 Game *, void *)
{
    Building *building = static_cast<Building *>(buildingEntity);
    if (!building || !other)
        return;

    const float nextX = other->position.x;
    const float nextZ = other->position.y;
    if (building->isEnterable &&
        building->walkPassable(nextX, nextZ,
                               other->old_position.x,
                               other->old_position.y))
        return;

    if (building->contains(nextX, nextZ, other->radius))
        other->position_set(other->old_position.x,
                            other->old_position.y);
}

void Building::collision(Entity *other, Game *game)
{
    collisionCallback(this, other, game, nullptr);
}

bool Building::contains(float pointX, float pointZ, float padding) const
{
    return fabsf(pointX - position.x) < halfWidth + padding &&
           fabsf(pointZ - position.y) < halfDepth + padding;
}

bool Building::isInside(float pointX, float pointZ) const
{
    return fabsf(pointX - position.x) < halfWidth &&
           fabsf(pointZ - position.y) < halfDepth;
}

bool Building::isDoorApproach(float pointX, float pointZ) const
{
    if (!isEnterable)
        return false;

    const uint8_t doorFacing = facing & 3;
    const bool sideways = (doorFacing & 1) != 0;
    const bool positive = doorFacing < 2;
    const float width = (sideways ? halfDepth : halfWidth) * 2.0f;
    const float doorHalfWidth =
        type == BUILDING_TYPE_GARAGE
            ? GARAGE_DOOR_HALF_RATIO * width
            : HOUSE_DOOR_HALF_RATIO * width;
    const float lateral = sideways ? pointZ - position.y : pointX - position.x;
    if (fabsf(lateral) > doorHalfWidth)
        return false;

    const float along = sideways ? pointX : pointZ;
    const float center = sideways ? position.x : position.y;
    const float halfForward = sideways ? halfWidth : halfDepth;
    const float front = center + (positive ? halfForward : -halfForward);
    if (along >= front - 0.90f && along <= front + 0.90f)
        return true;

    if (type != BUILDING_TYPE_GARAGE)
        return false;

    const float back = center - (positive ? halfForward : -halfForward);
    return along >= back - 0.90f && along <= back + 0.90f;
}

bool Building::doorCrossing(float aX, float aZ, float bX, float bZ) const
{
    // Step from outside into a door approach zone
    if (!isEnterable)
        return false;

    const uint8_t doorFacing = facing & 3;
    const bool sideways = (doorFacing & 1) != 0;
    const bool positive = doorFacing < 2;
    const float width = (sideways ? halfDepth : halfWidth) * 2.0f;
    const float doorHalfWidth =
        type == BUILDING_TYPE_GARAGE
            ? GARAGE_DOOR_HALF_RATIO * width
            : HOUSE_DOOR_HALF_RATIO * width;
    const float lateralPoint = sideways ? aZ - position.y : aX - position.x;
    const float lateralFrom = sideways ? bZ - position.y : bX - position.x;
    if (fabsf(lateralPoint) > doorHalfWidth || fabsf(lateralFrom) > doorHalfWidth)
        return false;

    const float alongPoint = sideways ? aX : aZ;
    const float alongFrom = sideways ? bX : bZ;
    const float center = sideways ? position.x : position.y;
    const float halfForward = sideways ? halfWidth : halfDepth;
    const float front = center + (positive ? halfForward : -halfForward);
    if (fabsf(alongPoint - front) <= 0.90f &&
        (positive ? alongFrom >= front : alongFrom <= front))
        return true;
    if (type != BUILDING_TYPE_GARAGE)
        return false;

    const float back = center - (positive ? halfForward : -halfForward);
    return fabsf(alongPoint - back) <= 0.90f &&
           (positive ? alongFrom <= back : alongFrom >= back);
}

bool Building::walkPassable(float pointX, float pointZ,
                            float fromX, float fromZ) const
{
    if (!isEnterable)
        return false;

    const bool pointInside = isInside(pointX, pointZ);
    const bool fromInside = isInside(fromX, fromZ);
    const bool pointAtDoor = isDoorApproach(pointX, pointZ);
    const bool fromAtDoor = isDoorApproach(fromX, fromZ);
    const bool doorCrossed = doorCrossing(pointX, pointZ, fromX, fromZ);

    if (pointInside)
        return fromInside || fromAtDoor || doorCrossed;
    if (pointAtDoor)
        return fromInside || fromAtDoor || doorCrossed;
    return false;
}

bool Building::intersectsSegment(float x0, float z0, float x1, float z1) const
{
    const float left = position.x - halfWidth;
    const float right = position.x + halfWidth;
    const float near = position.y - halfDepth;
    const float far = position.y + halfDepth;
    const float dx = x1 - x0;
    const float dz = z1 - z0;
    float begin = 0.0f;
    float end = 1.0f;

    if (-0.0001f < dx && dx < 0.0001f)
    {
        if (x0 < left || x0 > right)
            return false;
    }
    else
    {
        const float inverse = 1.0f / dx;
        float enter = (left - x0) * inverse;
        float leave = (right - x0) * inverse;
        if (enter > leave)
        {
            const float swap = enter;
            enter = leave;
            leave = swap;
        }
        if (enter > begin)
            begin = enter;
        if (leave < end)
            end = leave;
        if (begin > end)
            return false;
    }

    if (-0.0001f < dz && dz < 0.0001f)
    {
        if (z0 < near || z0 > far)
            return false;
    }
    else
    {
        const float inverse = 1.0f / dz;
        float enter = (near - z0) * inverse;
        float leave = (far - z0) * inverse;
        if (enter > leave)
        {
            const float swap = enter;
            enter = leave;
            leave = swap;
        }
        if (enter > begin)
            begin = enter;
        if (leave < end)
            end = leave;
        if (begin > end)
            return false;
    }

    return true;
}