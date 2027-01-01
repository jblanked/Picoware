#include "game.hpp"
#include "weapon.hpp"
#include "pico-game-engine/engine/camera.hpp"
#include "pico-game-engine/engine/engine.hpp"
#include "pico-game-engine/engine/sprite3d.hpp"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include HTTP_INCLUDE
#include JSON_INCLUDE

#ifndef PICO_GTA_WS_PORT
#define PICO_GTA_WS_PORT 80
#endif

#ifndef PICO_GTA_TRAFFIC_CRASH_GRACE_FRAMES
#define PICO_GTA_TRAFFIC_CRASH_GRACE_FRAMES 600
#endif

float PicoGTA::absoluteFloat(float value) const
{
    return value < 0.0f ? -value : value;
}

bool PicoGTA::addEntityToLevel(Level *level, Entity *entity) const
{
    if (!level || !entity)
        return false;
    const int oldCount = level->getEntityCount();
    level->entity_add(entity);
    if (level->getEntityCount() != oldCount + 1)
    {
        ENGINE_MEM_DELETE entity;
        return false;
    }
    return true;
}

bool PicoGTA::appendJsonQuoted(char *output, size_t capacity, size_t &position,
                               const char *text) const
{
    if (!output || !text || position >= capacity || capacity - position < 2)
        return false;
    output[position++] = '"';
    for (size_t i = 0; text[i]; ++i)
    {
        const unsigned char value = (unsigned char)text[i];
        if (value < 0x20)
            return false;
        if (value == '"' || value == '\\')
        {
            if (position + 2 >= capacity)
                return false;
            output[position++] = '\\';
        }
        else if (position + 1 >= capacity)
        {
            return false;
        }
        output[position++] = (char)value;
    }
    if (position + 1 >= capacity)
        return false;
    output[position++] = '"';
    output[position] = '\0';
    return true;
}

float PicoGTA::clampFloat(float value, float lower, float upper) const
{
    if (value < lower)
        return lower;
    if (value > upper)
        return upper;
    return value;
}

int PicoGTA::clampInt(int value, int lower, int upper) const
{
    if (value < lower)
        return lower;
    if (value > upper)
        return upper;
    return value;
}

bool PicoGTA::copyText(char *destination, size_t capacity, const char *source) const
{
    if (!destination || capacity == 0)
        return false;
    if (!source)
        source = "";

    size_t index = 0;
    while (index + 1 < capacity && source[index])
    {
        destination[index] = source[index];
        ++index;
    }
    destination[index] = '\0';
    return source[index] == '\0';
}

bool PicoGTA::getJsonInt(const char *key, const char *json, int &value) const
{
    char text[24];
    if (!getJsonString(key, json, text, sizeof(text)))
        return false;
    return parseDecimalInt(text, value);
}

bool PicoGTA::getJsonString(const char *key, const char *json, char *output,
                            size_t capacity) const
{
    if (!key || !json || !output || capacity == 0)
        return false;
    char *value = JSON_GET_VALUE(key, json);
    if (!value)
        return false;
    const bool copied = copyText(output, capacity, value);
    ENGINE_MEM_FREE(value);
    return copied;
}

void PicoGTA::getServerError(const char *json, char *error, size_t capacity)
{
    char value[96];
    if (getJsonString("error", json, value, sizeof(value)) &&
        value[0] && strcmp(value, "false") != 0 && strcmp(value, "null") != 0)
    {
        copyText(error, capacity, value);
    }
    else if (getJsonString("detail", json, value, sizeof(value)) && value[0])
    {
        copyText(error, capacity, value);
    }
}

bool PicoGTA::hasJsonObjectShape(const char *text) const
{
    if (!text)
        return false;
    while (*text == ' ' || *text == '\t' || *text == '\r' || *text == '\n')
        ++text;
    if (*text != '{')
        return false;
    const char *end = text + strlen(text);
    while (end > text && (end[-1] == ' ' || end[-1] == '\t' ||
                          end[-1] == '\r' || end[-1] == '\n'))
        --end;
    return end > text + 1 && end[-1] == '}';
}

float PicoGTA::maxFloat(float left, float right) const
{
    return left > right ? left : right;
}

float PicoGTA::minFloat(float left, float right) const
{
    return left < right ? left : right;
}

bool PicoGTA::packMultiplayerMessage(const char *playerId, const char *type,
                                     float x, float z, float headingValue, bool inCarState,
                                     char *output, size_t capacity) const
{
    if (!playerId || !type || !output || capacity == 0)
        return false;
    char xText[24];
    char zText[24];
    char headingText[24];
    if (!formatFloatAscii(xText, sizeof(xText), x) ||
        !formatFloatAscii(zText, sizeof(zText), z) ||
        !formatFloatAscii(headingText, sizeof(headingText), headingValue))
        return false;
    const int length = snprintf(output, capacity, "%s,%s,%s,%s,%s,%d",
                                playerId, type, xText, zText, headingText,
                                inCarState ? 1 : 0);
    return length > 0 && (size_t)length < capacity && length <= 160;
}

bool PicoGTA::parseDecimalInt(const char *text, int &value) const
{
    if (!text || !text[0])
        return false;
    int sign = 1;
    size_t index = 0;
    if (text[index] == '-')
    {
        sign = -1;
        ++index;
    }
    if (!text[index])
        return false;

    int result = 0;
    for (; text[index]; ++index)
    {
        if (text[index] < '0' || text[index] > '9')
            return false;
        const int digit = text[index] - '0';
        if (result > 1000000)
            return false;
        result = result * 10 + digit;
    }
    value = result * sign;
    return true;
}

bool PicoGTA::parseFloatAscii(const char *text, float &value) const
{
    if (!text || !text[0])
        return false;
    const size_t length = strlen(text);
    if (length > 16)
        return false;

    int sign = 1;
    size_t index = 0;
    if (text[index] == '-')
    {
        sign = -1;
        ++index;
    }
    if (index == length)
        return false;

    float integer = 0.0f;
    float fraction = 0.0f;
    float place = 0.1f;
    bool decimalSeen = false;
    bool digitSeen = false;
    for (; index < length; ++index)
    {
        const char character = text[index];
        if (character == '.' && !decimalSeen)
        {
            decimalSeen = true;
            continue;
        }
        if (character < '0' || character > '9')
            return false;
        digitSeen = true;
        const int digit = character - '0';
        if (decimalSeen)
        {
            fraction += digit * place;
            place *= 0.1f;
        }
        else
        {
            integer = integer * 10.0f + digit;
            if (integer > 1000000.0f)
                return false;
        }
    }
    if (!digitSeen)
        return false;
    value = sign * (integer + fraction);
    return true;
}

bool PicoGTA::parseMultiplayerMessage(const char *message,
                                      ParsedMultiplayerMessage &parsed) const
{
    if (!message)
        return false;
    const size_t length = strlen(message);
    if (length == 0 || length > 160)
        return false;

    char buffer[161];
    if (!copyText(buffer, sizeof(buffer), message))
        return false;
    char *fields[6] = {buffer, nullptr, nullptr, nullptr, nullptr, nullptr};
    int fieldCount = 1;
    for (size_t i = 0; i < length; ++i)
    {
        if (buffer[i] == ',')
        {
            if (fieldCount >= 6)
                return false;
            buffer[i] = '\0';
            fields[fieldCount++] = &buffer[i + 1];
        }
    }
    if (fieldCount != 6 || !fields[0][0] || strlen(fields[0]) > 100)
        return false;
    if (!copyText(parsed.playerId, sizeof(parsed.playerId), fields[0]))
        return false;

    if (strcmp(fields[1], "leave") == 0)
    {
        parsed.leave = true;
        parsed.x = 0.0f;
        parsed.z = 0.0f;
        parsed.heading = 0.0f;
        parsed.inCar = false;
        return true;
    }
    if (strcmp(fields[1], "state") != 0)
        return false;

    if (!parseFloatAscii(fields[2], parsed.x) ||
        !parseFloatAscii(fields[3], parsed.z) ||
        !parseFloatAscii(fields[4], parsed.heading))
        return false;
    if (strcmp(fields[5], "0") == 0)
        parsed.inCar = false;
    else if (strcmp(fields[5], "1") == 0)
        parsed.inCar = true;
    else
        return false;
    parsed.leave = false;
    return true;
}

bool PicoGTA::formatFloatAscii(char *output, size_t capacity, float value) const
{
    const uint32_t scale = 1000;
    const bool negative = value < 0.0f;
    const uint32_t scaled = (uint32_t)(absoluteFloat(value) * scale + 0.5f);
    const int length = snprintf(output, capacity, "%s%lu.%03lu",
                                negative && scaled ? "-" : "",
                                (unsigned long)(scaled / scale),
                                (unsigned long)(scaled % scale));
    return length > 0 && (size_t)length < capacity;
}

int PicoGTA::scaleX(Draw *canvas, float value) const
{
    if (!canvas)
        return (int)value;
    return (int)(value * canvas->getDisplaySize().x / 320.0f);
}

int PicoGTA::scaleY(Draw *canvas, float value) const
{
    if (!canvas)
        return (int)value;
    return (int)(value * canvas->getDisplaySize().y / 320.0f);
}

int PicoGTA::textWidth(Draw *canvas, const char *text) const
{
    if (!canvas || !text)
        return 0;
#ifdef ENGINE_FONT_STRING_WIDTH
    return (int)ENGINE_FONT_STRING_WIDTH(canvas->getCurrentFontSize(), text);
#else
    return (int)strlen(text) * 6;
#endif
}

int PicoGTA::fontHeight() const
{
#ifdef ENGINE_FONT_STRING_WIDTH
    return Font12.height;
#else
    return 8;
#endif
}

void PicoGTA::drawText(Draw *canvas, int x, int y, const char *text, uint16_t color) const
{
    if (!canvas || !text)
        return;
    const Vector size = canvas->getDisplaySize();
    x = clampInt(x, 0, (int)size.x);
    y = clampInt(y, 0, (int)size.y);
    canvas->text((uint16_t)x, (uint16_t)y, text, color);
}

void PicoGTA::drawCenteredText(Draw *canvas, int y, const char *text,
                               uint16_t color) const
{
    if (!canvas || !text)
        return;
    const int width = (int)canvas->getDisplaySize().x;
    drawText(canvas, (width - textWidth(canvas, text)) / 2, y, text, color);
}

void PicoGTA::drawFillRect(Draw *canvas, int x, int y, int width, int height,
                           uint16_t color) const
{
    if (!canvas || width <= 0 || height <= 0)
        return;
    const Vector size = canvas->getDisplaySize();
    if (x < 0)
    {
        width += x;
        x = 0;
    }
    if (y < 0)
    {
        height += y;
        y = 0;
    }
    if (x >= (int)size.x || y >= (int)size.y)
        return;
    if (x + width > (int)size.x)
        width = (int)size.x - x;
    if (y + height > (int)size.y)
        height = (int)size.y - y;
    if (width > 0 && height > 0)
        canvas->fillRectangle((uint16_t)x, (uint16_t)y, (uint16_t)width, (uint16_t)height, color);
}

void PicoGTA::drawOutlineRect(Draw *canvas, int x, int y, int width, int height,
                              uint16_t color) const
{
    if (!canvas || width <= 0 || height <= 0)
        return;
    const Vector size = canvas->getDisplaySize();
    x = clampInt(x, 0, (int)size.x);
    y = clampInt(y, 0, (int)size.y);
    width = clampInt(width, 0, (int)size.x - x);
    height = clampInt(height, 0, (int)size.y - y);
    if (width > 0 && height > 0)
        canvas->rectangle((uint16_t)x, (uint16_t)y, (uint16_t)width, (uint16_t)height, color);
}

PicoGTA::PicoGTA(const char *username, const char *password)
    : dayJustSwitched(true),
      draw(nullptr),
      engine(nullptr),
      frameClock(0),
      gameTime(nullptr),
      heading(cityPi * 0.5f),
      httpAction(REQUEST_NONE),
      httpRequestActive(false),
      inCar(false),
      inputPressed(false),
      isGameRunning(false),
      lastInput(-1),
      lastWalkKey(-1),
      landscape(),
      messageTimer(0),
      multiplayerConnectionState(CONNECTION_IDLE),
      multiplayerConnectStartMillis(0),
      multiplayerExitAfterLeave(false),
      multiplayerExitReady(false),
      multiplayerIdCounter(0),
      multiplayerLastSendFrame(0),
      multiplayerLobbyCount(0),
      multiplayerLobbyIndex(0),
      multiplayerMenuOriginTitle(false),
      multiplayerSelection(0),
      multiplayerView(VIEW_TITLE),
      player(nullptr),
      playerCar(nullptr),
      equippedWeapon(nullptr),
      remotePlayerCount(0),
      shouldExit(false),
      speed(0.0f),
      steering(0.0f),
      walkAimPending(0.0f),
      walkBackHeading(0.0f),
      walkReversing(false),
      lastDownFrame(0)
{
    multiplayerStatus[0] = '\0';
    multiplayerPlayerId[0] = '\0';
    multiplayerTargetLobbyId[0] = '\0';
    multiplayerLobbyId[0] = '\0';
    multiplayerLeaveNotice[0] = '\0';
    message[0] = '\0';
    for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
        traffic[i] = nullptr;
    for (int i = 0; i < PICO_GTA_WEAPON_TYPE_COUNT; ++i)
        weapons[i] = nullptr;
    for (int i = 0; i < PICO_GTA_PERSON_COUNT; ++i)
    {
        people[i] = nullptr;
        peopleSpeeds[i] = 0.0f;
    }
    for (int i = 0; i < MAX_REMOTE_PLAYERS; ++i)
    {
        remotePlayers[i].active = false;
        remotePlayers[i].id[0] = '\0';
        remotePlayers[i].player = nullptr;
        remotePlayers[i].car = nullptr;
        remotePlayers[i].color = 0;
        remotePlayers[i].lastSeenFrame = 0;
    }
    for (int i = 0; i < MAX_LOBBIES; ++i)
    {
        multiplayerLobbies[i].id[0] = '\0';
        multiplayerLobbies[i].playerCount = 0;
        multiplayerLobbies[i].maxPlayers = 0;
    }

    player = ENGINE_MEM_NEW PicoGTAPlayer(username, password);
    if (!player)
    {
        ENGINE_LOG_INFO("[PicoGTA:PicoGTA] Failed to create PicoGTAPlayer instance\n");
        return;
    }
    player->setCity(this);

    gameTime = ENGINE_MEM_NEW PicoGTATime();
    if (!gameTime)
    {
        ENGINE_LOG_INFO("[PicoGTA:PicoGTA] Failed to create PicoGTATime instance\n");
        ENGINE_MEM_DELETE player;
        player = nullptr;
    }
}

PicoGTA::~PicoGTA()
{
    shouldExit = true;
    HTTP_WEBSOCKET_STOP();
    stopGame();
    if (trafficLightModel)
    {
        ENGINE_MEM_DELETE trafficLightModel;
        trafficLightModel = nullptr;
    }
    for (int i = 0; i < 3; ++i)
    {
        if (trafficLightTextures[i])
        {
            ENGINE_MEM_DELETE trafficLightTextures[i];
            trafficLightTextures[i] = nullptr;
        }
    }
    if (player)
    {
        ENGINE_MEM_DELETE player;
        player = nullptr;
    }
    if (gameTime)
    {
        ENGINE_MEM_DELETE gameTime;
        gameTime = nullptr;
    }
    if (draw)
    {
        ENGINE_MEM_DELETE draw;
        draw = nullptr;
    }
}

Game *PicoGTA::getGame() const
{
    return engine ? engine->getGame() : nullptr;
}

void PicoGTA::endGame()
{
    shouldExit = true;
    isGameRunning = false;
    HTTP_WEBSOCKET_STOP();
}

bool PicoGTA::initDraw()
{
    if (!draw)
    {
        draw = ENGINE_MEM_NEW Draw();
        if (!draw)
        {
            ENGINE_LOG_INFO("[PicoGTA:initDraw] Failed to create Draw instance\n");
            return false;
        }
    }
    return true;
}

void PicoGTA::resetInput()
{
    lastInput = -1;
    lastWalkKey = -1;
    if (multiplayerView != VIEW_GAME)
        walkAimPending = 0.0f;
    inputPressed = false;
    if (engine)
        engine->updateGameInput(-1);
}

void PicoGTA::run()
{
    if (shouldExit)
        return;
    if (!draw && !initDraw())
    {
        endGame();
        return;
    }
    if (!engine && !startGame())
    {
        ENGINE_LOG_INFO("[PicoGTA:run] Failed to start game\n");
        endGame();
        return;
    }

    engine->runAsync(false, false);
    if (shouldExit)
        return;

    if (multiplayerView != VIEW_GAME)
    {
        drawFullScreenMenu();
    }
    else
    {
        bool trafficVisibilityBeforeRender[PICO_GTA_TRAFFIC_COUNT] = {};
        bool personVisibilityBeforeRender[PICO_GTA_PERSON_COUNT] = {};
        bool renderVisibilityAdjusted = false;
        Game *activeGame = getGame();
        Camera *camera = activeGame ? activeGame->getCamera() : nullptr;
        if (camera && player)
        {
            Camera cullingCamera = *camera;
            if (cullingCamera.perspective == CAMERA_THIRD_PERSON)
            {
                const float directionLength = sqrtf(
                    player->direction.x * player->direction.x +
                    player->direction.y * player->direction.y);
                const float directionX =
                    directionLength < 0.001f
                        ? 1.0f
                        : player->direction.x / directionLength;
                const float directionY =
                    directionLength < 0.001f
                        ? 0.0f
                        : player->direction.y / directionLength;
                cullingCamera.position.x =
                    player->position.x - directionX * cullingCamera.distance;
                cullingCamera.position.y =
                    player->position.y - directionY * cullingCamera.distance;
                cullingCamera.direction.x = directionX;
                cullingCamera.direction.y = directionY;
                cullingCamera.plane = player->plane;
            }

            const Vector screen = draw->getDisplaySize();
            const Vector light(0.0f, 1.0f, 0.0f);
            auto boundsMayBeVisible =
                [&](const Entity *entity, float radius, float height)
            {
                const Vector minimum(
                    entity->position.x - radius, entity->position.z,
                    entity->position.y - radius);
                const Vector maximum(
                    entity->position.x + radius, entity->position.z + height,
                    entity->position.y + radius);
                return PicoGTABuildingModels::boundsMayBeVisible(
                    minimum, maximum, cullingCamera.position,
                    cullingCamera.direction, cullingCamera.height, screen,
                    false, light);
            };

            for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
            {
                PicoGTAVehicle *car = traffic[i];
                if (!car)
                    continue;
                trafficVisibilityBeforeRender[i] = car->is_visible;
                if (car->is_visible &&
                    !boundsMayBeVisible(
                        car, PicoGTAVehicle::VEHICLE_LENGTH * 0.5f, PicoGTAVehicle::VEHICLE_HEIGHT))
                {
                    car->is_visible = false;
                }
            }
            for (int i = 0; i < PICO_GTA_PERSON_COUNT; ++i)
            {
                PicoGTAPedestrian *person = people[i];
                if (!person)
                    continue;
                personVisibilityBeforeRender[i] = person->is_visible;
                if (person->is_visible &&
                    !boundsMayBeVisible(person, 1.0f, 2.0f))
                {
                    person->is_visible = false;
                }
            }
            renderVisibilityAdjusted = true;
        }

        auto updateGameEntityBounds = [&](Entity *entity)
        {
            if (!entity || !entity->is_visible || !entity->aabb_dirty ||
                !entity->has3DSprite())
                return;

            const float depth =
                entity->size.z > 0.0f ? entity->size.z : entity->size.y;
            if (entity->size.x <= 0.0f || depth <= 0.0f)
                return;

            entity->sprite_3d->setPosition(entity->position);
            entity->sprite_3d->setRotation(entity->sprite_rotation);
            entity->sprite_3d->setScale(entity->sprite_scale);

            const float height =
                entity->size.z > 0.0f ? entity->size.y : PicoGTAVehicle::VEHICLE_HEIGHT;
            const float margin = entity->size.z > 0.0f ? 0.1f : 0.05f;
            const float scale = fabsf(entity->sprite_3d->getScale());
            const float halfWidth =
                entity->size.x * scale * 0.5f + margin;
            const float halfDepth =
                depth * scale * 0.5f + margin;
            const float rotation = entity->sprite_3d->getRotation();
            const float cosine = fabsf(cosf(rotation));
            const float sine = fabsf(sinf(rotation));
            const float extentX = cosine * halfWidth + sine * halfDepth;
            const float extentZ = sine * halfWidth + cosine * halfDepth;

            entity->aabb_min = Vector(
                entity->position.x - extentX, entity->position.z - margin,
                entity->position.y - extentZ);
            entity->aabb_max = Vector(
                entity->position.x + extentX,
                entity->position.z + height + margin,
                entity->position.y + extentZ);
            entity->aabb_dirty = false;
        };
        updateGameEntityBounds(player);
        updateGameEntityBounds(playerCar);
        for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
            updateGameEntityBounds(traffic[i]);
        for (int i = 0; i < PICO_GTA_PERSON_COUNT; ++i)
            updateGameEntityBounds(people[i]);
        for (int i = 0; i < MAX_REMOTE_PLAYERS; ++i)
        {
            if (!remotePlayers[i].active)
                continue;
            updateGameEntityBounds(remotePlayers[i].player);
            updateGameEntityBounds(remotePlayers[i].car);
        }
        landscape.beginRender();
#ifdef PICO_GTA_TRACK_LIGHT_DIRECTION
        Level *level = activeGame->current_level;
        groundShadowColor = level->getShadowColor();
        // Ground shadows are composited before solid geometry. Suppress the
        // engine's per-triangle shadows while rendering the city.
        if (groundShadowColor)
            level->setShadowColor(0);
#endif
        engine->render();
#ifdef PICO_GTA_TRACK_LIGHT_DIRECTION
        if (groundShadowColor)
            level->setShadowColor(groundShadowColor);
#endif
        if (renderVisibilityAdjusted)
        {
            for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
                if (traffic[i])
                    traffic[i]->is_visible = trafficVisibilityBeforeRender[i];
            for (int i = 0; i < PICO_GTA_PERSON_COUNT; ++i)
                if (people[i])
                    people[i]->is_visible = personVisibilityBeforeRender[i];
        }
    }
}

bool PicoGTA::startGame()
{
    if (engine)
        return true;
    if (!draw || !player)
        return false;

    Camera *camera = ENGINE_MEM_NEW Camera(
        Vector(0.0f, 0.0f), Vector(0.0f, 1.0f), Vector(-0.72f, 0.0f),
        cameraBaseHeight, 8.2f, CAMERA_THIRD_PERSON);
    if (!camera)
        return false;

    Game *game = ENGINE_MEM_NEW Game(
        "Pico City", draw->getDisplaySize(), draw,
        PicoGTALandscape::COLOR_LINE, PicoGTALandscape::COLOR_SKY, camera);
    if (!game)
    {
        ENGINE_MEM_DELETE camera;
        return false;
    }

    auto failStart = [this, &game]() -> bool
    {
        landscape.release();
        ENGINE_MEM_DELETE game;
        game = nullptr;
        playerCar = nullptr;
        for (int i = 0; i < TRAFFIC_LIGHT_COUNT; ++i)
            trafficLights[i] = nullptr;
        for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
            traffic[i] = nullptr;
        for (int i = 0; i < PICO_GTA_PERSON_COUNT; ++i)
            people[i] = nullptr;
        world.configure(0, 0);
        isGameRunning = false;
        return false;
    };

    Level *level = ENGINE_MEM_NEW Level("Downtown", draw->getDisplaySize(), game);
    if (!level)
    {
        ENGINE_LOG_INFO("[PicoGTA:startGame] Failed to create city level\n");
        return failStart();
    }
    game->level_add(level);
    level->setLightDirection(-0.35f, 1.0f, -0.5f);
    level->setShadowColor(0);

    CallbackEntityDrawGame backgroundCallback;
    backgroundCallback.fn = &PicoGTA::backgroundRender;
    backgroundCallback.ctx = this;
    Entity *background = ENGINE_MEM_NEW Entity(
        "Background", ENTITY_3D_SPRITE, Vector(0.0f, 2000.0f), Vector(1.0f, 1.0f),
        nullptr, nullptr, nullptr, CallbackEntityGame(), CallbackEntityGame(),
        CallbackEntityGame(), backgroundCallback, CallbackEntityEntityGame(),
        false, SPRITE_3D_NONE, PicoGTALandscape::COLOR_BLACK);
    if (!addEntityToLevel(level, background))
    {
        ENGINE_LOG_INFO("[PicoGTA:startGame] Failed to add background entity\n");
        return failStart();
    }

    if (!landscape.create(level))
    {
        ENGINE_LOG_INFO("[PicoGTA:startGame] Failed to create city landscape\n");
        return failStart();
    }

    player->setCity(this);
    player->position.x = PicoGTALandscape::SIDEWALK_OFFSET;
    player->position.y = -10.0f;
    landscape.applyRoadElevation(player);
    camera->height = cameraBaseHeight + player->position.z;
    player->direction.x = 0.0f;
    player->direction.y = 1.0f;
    player->plane.x = -0.72f;
    player->plane.y = 0.0f;
    player->set3DSpriteRotation(0.0f);
    player->is_visible = true;
    const int oldPlayerCount = level->getEntityCount();
    level->entity_add(player);
    if (level->getEntityCount() != oldPlayerCount + 1)
    {
        ENGINE_LOG_INFO("[PicoGTA:startGame] Failed to add player to city level\n");
        return failStart();
    }

    PicoGTARoadLocation parked;
    const bool haveParked = landscape.sampleRoad(0, 0, -7.5f, 7.5f, parked);
    const float parkedX = haveParked ? parked.x : PicoGTALandscape::SIDEWALK_OFFSET;
    const float parkedZ = haveParked ? parked.z : 0.0f;
    playerCar = ENGINE_MEM_NEW PicoGTAVehicle(
        this, "PlayerCar", Vector(parkedX, parkedZ),
        PicoGTALandscape::COLOR_PLAYER, PICO_GTA_VEHICLE_PLAYER_CAR,
        PICO_GTA_VEHICLE_MODEL_SEDAN, 1);
    if (!playerCar || !playerCar->sprite_3d)
    {
        ENGINE_MEM_DELETE playerCar;
        playerCar = nullptr;
        ENGINE_LOG_INFO("[PicoGTA:startGame] Failed to create player car\n");
        return failStart();
    }
    playerCar->is_visible = true;
    if (!addEntityToLevel(level, playerCar))
    {
        playerCar = nullptr;
        ENGINE_LOG_INFO("[PicoGTA:startGame] Failed to add player car\n");
        return failStart();
    }
    playerCar->direction.x = parked.tangentX;
    playerCar->direction.y = parked.tangentZ;
    playerCar->plane.x = -0.72f;
    playerCar->plane.y = 0.0f;
    playerCar->setFacingDirection(parked.tangentX, parked.tangentZ);
    landscape.applyRoadElevation(playerCar);

    if (!spawnTrafficLights(level))
    {
        ENGINE_LOG_INFO("[PicoGTA:startGame] Failed to create traffic lights\n");
        return failStart();
    }
    for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
    {
        const bool police = i >= 4;
        const PicoGTAVehicleModel model =
            police ? (i == 4 ? PICO_GTA_VEHICLE_MODEL_POLICE_CAR
                             : PICO_GTA_VEHICLE_MODEL_POLICE_SUV)
                   : static_cast<PicoGTAVehicleModel>(i % 4);
        const int variant =
            police ? (i == 4 ? 0 : 1)
                   : (i / PICO_GTA_VEHICLE_MODEL_COUNT) % PICO_GTA_VEHICLE_TEXTURE_VARIANT_COUNT;
        traffic[i] = ENGINE_MEM_NEW PicoGTAVehicle(
            this, trafficNames[i], Vector(0.0f, 0.0f),
            carColors[i % 6], police ? PICO_GTA_VEHICLE_POLICE : PICO_GTA_VEHICLE_TRAFFIC,
            model, variant);
        if (!traffic[i] || !traffic[i]->sprite_3d)
        {
            ENGINE_MEM_DELETE traffic[i];
            traffic[i] = nullptr;
            ENGINE_LOG_INFO("[PicoGTA:startGame] Failed to create traffic car\n");
            return failStart();
        }
        if (!addEntityToLevel(level, traffic[i]))
        {
            traffic[i] = nullptr;
            ENGINE_LOG_INFO("[PicoGTA:startGame] Failed to add traffic car\n");
            return failStart();
        }
        spawnTraffic(i);
    }

    for (int i = 0; i < PICO_GTA_PERSON_COUNT; ++i)
    {
        peopleSpeeds[i] = fabsf(carMaxReverse) * 1.1f * (0.85f + (i % 4) * 0.05f);
        people[i] = ENGINE_MEM_NEW PicoGTAPedestrian(
            this, i, personNames[i], Vector(0.0f, 0.0f), personColors[i]);
        if (!people[i] || !people[i]->has3DSprite())
        {
            ENGINE_MEM_DELETE people[i];
            people[i] = nullptr;
            ENGINE_LOG_INFO("[PicoGTA:startGame] Failed to create pedestrian\n");
            return failStart();
        }
        people[i]->setWalkSpeed(peopleSpeeds[i]);
        if (!addEntityToLevel(level, people[i]))
        {
            people[i] = nullptr;
            ENGINE_LOG_INFO("[PicoGTA:startGame] Failed to add pedestrian\n");
            return failStart();
        }
        spawnPerson(i);
    }

    const char *weaponNames[PICO_GTA_WEAPON_TYPE_COUNT] = {
        "Pistol", "Submachine Gun", "Assault Rifle"};
    for (int i = 0; i < PICO_GTA_WEAPON_TYPE_COUNT; ++i)
    {
        const int variant = (int)cityMap.nextRandom(PICO_GTA_WEAPON_VARIANT_COUNT);
        weapons[i] = ENGINE_MEM_NEW PicoGTAWeapon(
            static_cast<PicoGTAWeaponType>(i), weaponNames[i],
            Vector(0.0f, 0.0f), variant);
        if (!weapons[i] || !weapons[i]->has3DSprite())
        {
            ENGINE_MEM_DELETE weapons[i];
            weapons[i] = nullptr;
            ENGINE_LOG_INFO("[PicoGTA:startGame] Failed to create weapon\n");
            return failStart();
        }
        if (!addEntityToLevel(level, weapons[i]))
        {
            weapons[i] = nullptr;
            ENGINE_LOG_INFO("[PicoGTA:startGame] Failed to add weapon\n");
            return failStart();
        }
        spawnWeapon(i);
    }

    world.configure(PICO_GTA_TRAFFIC_COUNT, PICO_GTA_PERSON_COUNT);
    nextColdSpawnFrame = 0; // cold tier starts filling immediately on a fresh game
    tickWorld();

    landscape.buildAround(player->position.x, player->position.y);
    if (landscape.hasGeometryError())
    {
        ENGINE_LOG_INFO("[PicoGTA:startGame] City geometry could not be built completely\n");
        return failStart();
    }

    engine = ENGINE_MEM_NEW GameEngine(game, 30.0f);
    if (!engine)
    {
        ENGINE_LOG_INFO("[PicoGTA:startGame] Failed to create game engine\n");
        return failStart();
    }
    inCar = false;
    speed = 0.0f;
    heading = cityPi * 0.5f;
    isGameRunning = true;
    return true;
}

void PicoGTA::stopGame()
{
    removeAllRemotePlayers();
    world.configure(0, 0);
    landscape.release();
    // Detach before the engine deletes levels
    playerCar = nullptr;
    for (int i = 0; i < TRAFFIC_LIGHT_COUNT; ++i)
        trafficLights[i] = nullptr;
    for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
        traffic[i] = nullptr;
    for (int i = 0; i < PICO_GTA_PERSON_COUNT; ++i)
        people[i] = nullptr;
    for (int i = 0; i < PICO_GTA_WEAPON_TYPE_COUNT; ++i)
        weapons[i] = nullptr;
    equippedWeapon = nullptr;
    if (engine)
    {
        engine->stop();
        ENGINE_MEM_DELETE engine;
        engine = nullptr;
    }
    if (player)
    {
        player->is_active = false;
        player->is_visible = true;
    }
    inCar = false;
    speed = 0.0f;
    isGameRunning = false;
}

void PicoGTA::update()
{
    if (!engine || getGame() == nullptr || !draw || shouldExit)
        return;

    int key = getGame()->input;

    if (key < 0)
    {
        lastInput = -1;
        inputPressed = false;
    }
    else
    {
        lastInput = key;
        inputPressed = true;
    }

    if (gameTime)
    {
        gameTime->tick();
#ifdef PICO_GTA_TRACK_LIGHT_DIRECTION
        // Track light direction by time
        Level *level = getGame()->current_level;
        if (level)
        {
            const uint16_t t = gameTime->getTime();
            const uint16_t quarter = TICKS_PER_DAY / 4;
            float lx, ly, lz;
            if (gameTime->getTimeOfDay() == PICO_GTA_TIME_DAY)
            {
                // Sun arcs east -> west across 06:00 .. 18:00
                const float p = (float)(t - quarter) / (float)quarter;
                const float a = (1.0f - p * 2.0f) * (M_PI / 3.0f);
                lx = sinf(a);
                // Tilt the daylight arc 30 degrees south of vertical. The
                // same sun casts every shadow, including at solar noon.
                const float arcHeight = cosf(a);
                ly = arcHeight * 0.8660254f;
                lz = -arcHeight * 0.5f;
            }
            else
            {
                // Night: dim, low moon, spanning 18:00 through midnight to 06:00
                const uint16_t tn = t >= quarter * 3 ? t - quarter * 3 : t + quarter;
                const float p = (float)tn / (float)(quarter * 2);
                const float a = (p * 2.0f - 1.0f) * (M_PI / 6.0f);
                lx = sinf(a) * 0.3f;
                ly = fabsf(cosf(a)) * 0.15f + 0.05f;
                lz = 0.0f;
            }
            // Fade triangle shadows out smoothly instead of flipping at night.
            level->setShadowColor(PicoGTABlendRGB565(0x39E7, 0x0000, gameTime->getDarkness()));
            const float len = sqrtf(lx * lx + ly * ly + lz * lz);
            if (len > 0.001f)
                level->setLightDirection(lx / len, ly / len, lz / len);
        }
#endif
    }
    ++frameClock;

    pollMultiplayerHttp();
    pollMultiplayerWebSocket();
    updateMultiplayer();
    if (multiplayerExitReady)
    {
        multiplayerExitReady = false;
        endGame();
        return;
    }

    if (multiplayerView != VIEW_GAME)
    {
        handleMenuInput();
        ENGINE_DELAY_MS(33);
        resetInput();
        return;
    }

    if (wasInputPressed(INPUT_KEY_BACK))
    {
        multiplayerMenuOriginTitle = false;
        mapFocused = false;
        multiplayerMenuSub = -1;
        multiplayerView = VIEW_MENU;
        multiplayerSelection = 0;
        ENGINE_DELAY_MS(33);
        resetInput();
        return;
    }

    if (!engine)
    {
        multiplayerView = VIEW_TITLE;
        multiplayerSelection = 0;
        ENGINE_DELAY_MS(33);
        resetInput();
        return;
    }

    tickWorld();

#ifdef PICO_GTA_DELAY_MS
    ENGINE_DELAY_MS(PICO_GTA_DELAY_MS);
#endif
}

void PicoGTA::backgroundRender(Entity *entity, Draw *canvas, Game *game, void *context)
{
    (void)entity;
    PicoGTA *city = (PicoGTA *)context;
    if (city)
    {
        city->drawBackground(canvas);
#ifdef PICO_GTA_TRACK_LIGHT_DIRECTION
        if (city->groundShadowColor)
            city->drawGroundShadows(canvas, game);
#else
        (void)game;
#endif
    }
}

bool PicoGTA::carBlocked(float x, float z, int skipIndex,
                         int trafficAxis, int trafficLine,
                         int trafficDirection) const
{
    const bool candidateIsTraffic = skipIndex >= 0 && skipIndex < PICO_GTA_TRAFFIC_COUNT;
    const bool candidateIsCar = candidateIsTraffic || inCar;
    const float halfWidth = PicoGTAVehicle::VEHICLE_WIDTH * 0.5f;
    const float halfLength = PicoGTAVehicle::VEHICLE_LENGTH * 0.5f;
    float candidateHalfX = player ? player->size.x * 0.5f : halfWidth;
    float candidateHalfZ = player ? player->size.z * 0.5f : halfLength;

    if (candidateIsTraffic)
    {
        const int axis = trafficAxis == 1 ? 1 : 0;
        candidateHalfX = axis == 1 ? halfLength : halfWidth;
        candidateHalfZ = axis == 1 ? halfWidth : halfLength;
    }
    else if (inCar)
    {
        const float directionX = cosf(heading);
        const float directionZ = sinf(heading);
        candidateHalfX =
            halfLength * absoluteFloat(directionX) +
            halfWidth * absoluteFloat(directionZ);
        candidateHalfZ =
            halfLength * absoluteFloat(directionZ) +
            halfWidth * absoluteFloat(directionX);
    }

    if (!inCar && playerCar && playerCar->is_visible)
    {
        const float dx = playerCar->direction.x;
        const float dz = playerCar->direction.y;
        const float offsetX = x - playerCar->position.x;
        const float offsetZ = z - playerCar->position.y;
        const float lengthMargin = candidateHalfX * absoluteFloat(dx) + candidateHalfZ * absoluteFloat(dz);
        const float widthMargin = candidateHalfX * absoluteFloat(dz) + candidateHalfZ * absoluteFloat(dx);
        if (absoluteFloat(offsetX * dx + offsetZ * dz) < halfLength + lengthMargin &&
            absoluteFloat(offsetX * dz - offsetZ * dx) < halfWidth + widthMargin)
        {
            return true;
        }
    }

    for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
    {
        PicoGTAVehicle *car = traffic[i];
        if (i == skipIndex || !car || !car->is_visible)
            continue;

        const bool carAlongX = car->getTrafficAxis() == 1;
        const float carHalfX = carAlongX ? halfLength : halfWidth;
        const float carHalfZ = carAlongX ? halfWidth : halfLength;
        float collisionX = candidateHalfX + carHalfX;
        float collisionZ = candidateHalfZ + carHalfZ;
        const bool sameTrafficLane =
            candidateIsTraffic &&
            trafficAxis == car->getTrafficAxis() &&
            trafficLine == car->getTrafficLine() &&
            trafficDirection == car->getTrafficDirection();
        if (sameTrafficLane)
        {
            if (trafficAxis == 1)
                collisionX += trafficGap;
            else
                collisionZ += trafficGap;
        }
        else if (candidateIsTraffic &&
                 trafficAxis == car->getTrafficAxis() &&
                 trafficLine == car->getTrafficLine() &&
                 trafficDirection != car->getTrafficDirection())
        {
            // Opposite-lane boxes overlap on bends.
            // Relax perpendicular axis.
            if (trafficAxis == 1)
                collisionZ -= trafficOffset;
            else
                collisionX -= trafficOffset;
        }

        if (absoluteFloat(x - car->position.x) < collisionX &&
            absoluteFloat(z - car->position.y) < collisionZ)
        {
            return true;
        }
    }

    if (candidateIsTraffic && player)
    {
        float playerHalfX = player->size.x * 0.5f;
        float playerHalfZ = player->size.z * 0.5f;
        if (inCar)
        {
            const float directionX = cosf(heading);
            const float directionZ = sinf(heading);
            playerHalfX =
                halfLength * absoluteFloat(directionX) +
                halfWidth * absoluteFloat(directionZ);
            playerHalfZ =
                halfLength * absoluteFloat(directionZ) +
                halfWidth * absoluteFloat(directionX);
        }
        if (absoluteFloat(x - player->position.x) < candidateHalfX + playerHalfX &&
            absoluteFloat(z - player->position.y) < candidateHalfZ + playerHalfZ)
        {
            return true;
        }
    }

    for (int i = 0; i < PICO_GTA_PERSON_COUNT; ++i)
    {
        PicoGTAPedestrian *person = people[i];
        if (!person || !person->is_visible)
            continue;
        const float collisionX = candidateIsCar
                                     ? candidateHalfX + person->size.x * 0.5f
                                     : 0.525f + person->size.x * 0.5f;
        const float collisionZ = candidateIsCar
                                     ? candidateHalfZ + person->size.z * 0.5f
                                     : 0.925f + person->size.z * 0.5f;
        if (absoluteFloat(x - person->position.x) < collisionX &&
            absoluteFloat(z - person->position.y) < collisionZ)
        {
            return true;
        }
    }
    return false;
}

int PicoGTA::trafficCarBlocker(float x, float z, int skipIndex,
                               int trafficAxis, int trafficLine,
                               int trafficDirection) const
{
    (void)trafficLine;
    (void)trafficDirection;
    const float halfWidth = PicoGTAVehicle::VEHICLE_WIDTH * 0.5f;
    const float halfLength = PicoGTAVehicle::VEHICLE_LENGTH * 0.5f;
    const int axis = trafficAxis == 1 ? 1 : 0;
    const float candidateHalfX = axis == 1 ? halfLength : halfWidth;
    const float candidateHalfZ = axis == 1 ? halfWidth : halfLength;
    for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
    {
        PicoGTAVehicle *car = traffic[i];
        if (i == skipIndex || !car || !car->is_visible)
            continue;
        // Only perpendicular cars T-bone.
        // Same-axis queue waits.
        if (car->getTrafficAxis() == axis)
            continue;
        const bool carAlongX = car->getTrafficAxis() == 1;
        const float carHalfX = carAlongX ? halfLength : halfWidth;
        const float carHalfZ = carAlongX ? halfWidth : halfLength;
        if (absoluteFloat(x - car->position.x) < candidateHalfX + carHalfX &&
            absoluteFloat(z - car->position.y) < candidateHalfZ + carHalfZ)
            return i;
    }
    return -1;
}

int PicoGTA::trafficAheadBlocker(float x, float z, int skipIndex,
                                 int trafficAxis, int trafficLine,
                                 int trafficDirection) const
{
    const float halfWidth = PicoGTAVehicle::VEHICLE_WIDTH * 0.5f;
    const float halfLength = PicoGTAVehicle::VEHICLE_LENGTH * 0.5f;
    const int axis = trafficAxis == 1 ? 1 : 0;
    const float candidateHalfX = axis == 1 ? halfLength : halfWidth;
    const float candidateHalfZ = axis == 1 ? halfWidth : halfLength;
    for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
    {
        PicoGTAVehicle *car = traffic[i];
        if (i == skipIndex || !car || !car->is_visible)
            continue;
        // Same-lane, same-direction: directly ahead.
        if (car->getTrafficAxis() != axis ||
            car->getTrafficLine() != trafficLine ||
            car->getTrafficDirection() != trafficDirection)
            continue;
        const bool carAlongX = car->getTrafficAxis() == 1;
        const float carHalfX = carAlongX ? halfLength : halfWidth;
        const float carHalfZ = carAlongX ? halfWidth : halfLength;
        float collisionX = candidateHalfX + carHalfX;
        float collisionZ = candidateHalfZ + carHalfZ;
        if (axis == 1)
            collisionX += trafficGap;
        else
            collisionZ += trafficGap;
        if (absoluteFloat(x - car->position.x) < collisionX &&
            absoluteFloat(z - car->position.y) < collisionZ)
            return i;
    }
    return -1;
}

float PicoGTA::trafficLaneOffset(int axis, int direction) const
{
    // Axis 0 follows +Z and axis 1 follows +X; offset toward each direction's right.
    const float axisSide = axis == 0 ? -1.0f : 1.0f;
    const float directionSide = direction > 0 ? 1.0f : -1.0f;
    return axisSide * directionSide * trafficOffset;
}

// The sidewalk side is away from the road centre: if the pedestrian
// is on the +side of the centre, the sidewalk is to the left/right
// according to the travel direction's right vector.
int PicoGTA::sidewalkSideSign(float x, float z, float directionX,
                              float directionZ) const
{
    const float spacing = PicoGTALandscape::ROAD_SPACING;
    const bool vertical = absoluteFloat(directionZ) >= absoluteFloat(directionX);
    const int line = (int)roundf((vertical ? x : z) / spacing);
    const float centre = line * spacing;
    // Road profile bends shift the centre; sample the centre point.
    PicoGTARoadLocation center;
    if (landscape.sampleRoad(vertical ? 0 : 1, line, vertical ? z : x,
                             0.0f, center))
    {
        const float centreAcross = vertical ? center.x : center.z;
        const float side = (vertical ? x : z) - centreAcross;
        const float rightAcross = vertical ? directionZ : -directionX;
        return (side * rightAcross >= 0.0f) ? 1 : -1;
    }
    const float side = (vertical ? x : z) - centre;
    const float rightAcross = vertical ? directionZ : -directionX;
    return (side * rightAcross >= 0.0f) ? 1 : -1;
}

bool PicoGTA::personBlocked(float x, float z, int skipIndex,
                            float fromX, float fromZ, int &blockingPerson) const
{
    blockingPerson = -1;
    float selfWidth = 0.681f;
    float selfDepth = 0.649f;
    if (skipIndex >= 0 && skipIndex < PICO_GTA_PERSON_COUNT && people[skipIndex])
    {
        selfWidth = people[skipIndex]->size.x;
        selfDepth = people[skipIndex]->size.z;
    }

    const float halfWidth = PicoGTAVehicle::VEHICLE_WIDTH * 0.5f;
    const float halfLength = PicoGTAVehicle::VEHICLE_LENGTH * 0.5f;

    for (int i = 0; i < PICO_GTA_PERSON_COUNT; ++i)
    {
        PicoGTAPedestrian *person = people[i];
        if (i == skipIndex || !person || !person->is_visible)
            continue;
        const float collisionX = (person->size.x + selfWidth) * 0.5f;
        const float collisionZ = (person->size.z + selfDepth) * 0.5f;
        const float candidateX = absoluteFloat(x - person->position.x);
        const float candidateZ = absoluteFloat(z - person->position.y);
        const float currentX = absoluteFloat(fromX - person->position.x);
        const float currentZ = absoluteFloat(fromZ - person->position.y);
        if (candidateX < collisionX && candidateZ < collisionZ &&
            (candidateX < currentX || candidateZ < currentZ))
        {
            blockingPerson = i;
            return true;
        }
    }

    for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
    {
        PicoGTAVehicle *car = traffic[i];
        if (!car || !car->is_visible)
            continue;
        const bool carAlongX = car->getTrafficAxis() == 1;
        const float collisionX = (carAlongX ? halfLength : halfWidth) + selfWidth * 0.5f;
        const float collisionZ = (carAlongX ? halfWidth : halfLength) + selfDepth * 0.5f;
        const float candidateX = absoluteFloat(x - car->position.x);
        const float candidateZ = absoluteFloat(z - car->position.y);
        const float currentX = absoluteFloat(fromX - car->position.x);
        const float currentZ = absoluteFloat(fromZ - car->position.y);
        if (candidateX < collisionX && candidateZ < collisionZ &&
            (candidateX < currentX || candidateZ < currentZ))
            return true;
    }

    if (player)
    {
        const float collisionX = (player->size.x + selfWidth) * 0.5f;
        const float collisionZ = (player->size.z + selfDepth) * 0.5f;
        const float candidateX = absoluteFloat(x - player->position.x);
        const float candidateZ = absoluteFloat(z - player->position.y);
        const float currentX = absoluteFloat(fromX - player->position.x);
        const float currentZ = absoluteFloat(fromZ - player->position.y);
        if (candidateX < collisionX && candidateZ < collisionZ &&
            (candidateX < currentX || candidateZ < currentZ))
            return true;
    }

    if (playerCar && playerCar->is_visible)
    {
        const float dx = absoluteFloat(playerCar->direction.x);
        const float dz = absoluteFloat(playerCar->direction.y);
        const float collisionX = halfLength * dx + halfWidth * dz + selfWidth * 0.5f;
        const float collisionZ = halfLength * dz + halfWidth * dx + selfDepth * 0.5f;
        const float candidateX = absoluteFloat(x - playerCar->position.x);
        const float candidateZ = absoluteFloat(z - playerCar->position.y);
        const float currentX = absoluteFloat(fromX - playerCar->position.x);
        const float currentZ = absoluteFloat(fromZ - playerCar->position.y);
        if (candidateX < collisionX && candidateZ < collisionZ &&
            (candidateX < currentX || candidateZ < currentZ))
            return true;
    }

    for (int i = 0; i < MAX_REMOTE_PLAYERS; ++i)
    {
        PicoGTAVehicle *car = remotePlayers[i].car;
        if (!remotePlayers[i].active || !car || !car->is_visible)
            continue;
        const float dx = absoluteFloat(car->direction.x);
        const float dz = absoluteFloat(car->direction.y);
        const float collisionX = halfLength * dx + halfWidth * dz + selfWidth * 0.5f;
        const float collisionZ = halfLength * dz + halfWidth * dx + selfDepth * 0.5f;
        const float candidateX = absoluteFloat(x - car->position.x);
        const float candidateZ = absoluteFloat(z - car->position.y);
        const float currentX = absoluteFloat(fromX - car->position.x);
        const float currentZ = absoluteFloat(fromZ - car->position.y);
        if (candidateX < collisionX && candidateZ < collisionZ &&
            (candidateX < currentX || candidateZ < currentZ))
            return true;
    }
    return false;
}

bool PicoGTA::spawnTrafficLights(Level *level)
{
    for (int i = 0; i < TRAFFIC_LIGHT_COUNT; ++i)
    {
        const TrafficLightApproach &approach = trafficLightApproaches[i % 4];
        PicoGTATrafficLight *light = ENGINE_MEM_NEW PicoGTATrafficLight(
            this, approach.axis, approach.rotation);
        if (!light || !light->sprite_3d)
        {
            ENGINE_MEM_DELETE light;
            return false;
        }
        if (!addEntityToLevel(level, light))
            return false;
        trafficLights[i] = light;
    }
    placeTrafficLights();
    return true;
}

void PicoGTA::placeTrafficLights()
{
    if (!player)
        return;
    const float spacing = PicoGTALandscape::ROAD_SPACING;
    // A visible light must be at one of the four nearest intersections.
    const int limit = PicoGTAMap::ROAD_GRID_LIMIT - 1; // the outermost roads have no lights
    const int baseX = (int)floorf(player->position.x / spacing);
    const int baseZ = (int)floorf(player->position.y / spacing);
    for (int ix = baseX; ix <= baseX + 1; ++ix)
    {
        for (int iz = baseZ; iz <= baseZ + 1; ++iz)
        {
            // Neighbouring intersections always differ in parity, so a light
            // keeps its place until its intersection is out of range.
            const int first = ((ix & 1) * 2 + (iz & 1)) * 4;
            const bool inCity = ix >= -limit && ix <= limit &&
                                iz >= -limit && iz <= limit;
            for (int i = 0; i < 4; ++i)
            {
                PicoGTATrafficLight *light = trafficLights[first + i];
                if (!light || light->isPlacedAt(ix, iz))
                    continue;
                if (!inCity)
                {
                    light->unplace();
                    continue;
                }
                light->place(ix, iz,
                             ix * spacing + trafficLightApproaches[i].x,
                             iz * spacing + trafficLightApproaches[i].z);
                landscape.applyRoadElevation(light);
            }
        }
    }
}

PicoGTATrafficLightState PicoGTA::trafficLightState(int axis, int line,
                                                    float targetAlong) const
{
    const int intersectionX = axis == 0
                                  ? line
                                  : (int)roundf(targetAlong / PicoGTALandscape::ROAD_SPACING);
    const int intersectionZ = axis == 0
                                  ? (int)roundf(targetAlong / PicoGTALandscape::ROAD_SPACING)
                                  : line;
    return PicoGTATrafficLight::stateForAxis(intersectionX, intersectionZ, axis,
                                             frameClock);
}

bool PicoGTA::trafficLightStop(int axis, int line, float along,
                               float targetAlong, int direction,
                               float &stopAlong) const
{
    if (trafficLightState(axis, line, targetAlong) !=
        PICO_GTA_TRAFFIC_LIGHT_RED)
        return false;
    stopAlong = targetAlong - (float)direction * PicoGTATrafficLight::STOP_DISTANCE;
    // At or past the stop line (but before the intersection): stay, do
    // not advance into it. Only allow a car already past the centre.
    return (float)direction * (stopAlong - along) >= 0.0f &&
           (float)direction * (targetAlong - along) > 0.0f;
}

// Approaching an intersection on its road, within 12 units ahead of the
// centre and not yet past the centre. Reports the light for the travel
// axis and whether the stop line (STOP_DISTANCE before the centre) is crossed.
bool PicoGTA::playerLightApproach(float x, float z, float directionX,
                                  float directionZ,
                                  PicoGTATrafficLightState &state,
                                  bool &pastStopLine) const
{
    const float spacing = PicoGTALandscape::ROAD_SPACING;
    const int ix = (int)roundf(x / spacing);
    const int iz = (int)roundf(z / spacing);
    if (ix < -4 || ix > 4 || iz < -4 || iz > 4)
        return false;
    const int axis = absoluteFloat(directionX) >= absoluteFloat(directionZ) ? 1 : 0;
    const float along = axis == 0 ? z : x;
    const float centreAlong = axis == 0 ? iz * spacing : ix * spacing;
    const float across = axis == 0 ? x - ix * spacing : z - iz * spacing;
    if (absoluteFloat(across) > 4.0f)
        return false;
    const int travelSign = axis == 0
                               ? (directionZ >= 0.0f ? 1 : -1)
                               : (directionX >= 0.0f ? 1 : -1);
    // Before the centre, within approach range.
    if (travelSign > 0 ? along > centreAlong || along < centreAlong - 12.0f
                       : along < centreAlong || along > centreAlong + 12.0f)
        return false;
    state = PicoGTATrafficLight::stateForAxis(ix, iz, axis, frameClock);
    pastStopLine = travelSign > 0
                       ? along >= centreAlong - PicoGTATrafficLight::STOP_DISTANCE
                       : along <= centreAlong + PicoGTATrafficLight::STOP_DISTANCE;
    return true;
}

bool PicoGTA::playerLightIsRed(float x, float z, float directionX,
                               float directionZ) const
{
    PicoGTATrafficLightState state;
    bool pastStopLine;
    // Block only once the move would cross the stop line, not past the centre.
    return playerLightApproach(x, z, directionX, directionZ, state, pastStopLine) &&
           pastStopLine && state == PICO_GTA_TRAFFIC_LIGHT_RED;
}

bool PicoGTA::playerLightIsYellow(float x, float z, float directionX,
                                  float directionZ) const
{
    PicoGTATrafficLightState state;
    bool pastStopLine;
    return playerLightApproach(x, z, directionX, directionZ, state, pastStopLine) &&
           state == PICO_GTA_TRAFFIC_LIGHT_YELLOW;
}

void PicoGTA::spawnTraffic(int index)
{
    if (index < 0 || index >= PICO_GTA_TRAFFIC_COUNT || !traffic[index] || !player)
        return;

    const float edge = PicoGTALandscape::WORLD_HALF - 4.0f;
    const float spacing = PicoGTALandscape::ROAD_SPACING;
    int axis = 0;
    int line = 0;
    int direction = 1;
    float along = 0.0f;
    PicoGTARoadLocation location;
    bool havePosition = false;
    for (int attempt = 0; attempt < TRAFFIC_SPAWN_ATTEMPTS; ++attempt)
    {
        axis = (int)cityMap.nextRandom(2);
        line = (int)cityMap.nextRandom((CITY_GRID_LIMIT - 1) * 2 + 1) - (CITY_GRID_LIMIT - 1);
        direction = cityMap.nextRandom(2) == 0 ? 1 : -1;
        along = axis == 0
                    ? player->position.y +
                          (float)cityMap.nextRandom(trafficSpawnRange * 2 + 1) -
                          trafficSpawnRange
                    : player->position.x +
                          (float)cityMap.nextRandom(trafficSpawnRange * 2 + 1) -
                          trafficSpawnRange;
        along = clampFloat(along, -edge, edge);
        const float lane = trafficLaneOffset(axis, direction);
        if (!landscape.sampleRoad(axis, line, along, lane, location))
            continue;
        if (carBlocked(location.x, location.z, index, axis, line, direction))
            continue;
        havePosition = true;
        break;
    }
    if (!havePosition)
        return;

    float targetAlong = direction == 1
                            ? ceilf(along / spacing) * spacing
                            : floorf(along / spacing) * spacing;
    if (targetAlong < -edge || targetAlong > edge ||
        (float)direction * (targetAlong - along) <= 0.0f)
    {
        direction = -direction;
        const float lane = trafficLaneOffset(axis, direction);
        if (!landscape.sampleRoad(axis, line, along, lane, location) ||
            carBlocked(location.x, location.z, index, axis, line, direction))
            return;
        targetAlong = direction == 1
                          ? ceilf(along / spacing) * spacing
                          : floorf(along / spacing) * spacing;
        if ((float)direction * (targetAlong - along) <= 0.0f)
            return;
    }
    const float lane = trafficLaneOffset(axis, direction);
    PicoGTARoadLocation target;
    if (!landscape.sampleRoad(axis, line, targetAlong, lane, target))
        return;

    traffic[index]->setTrafficState(index, axis, line, direction, trafficSpeed);
    traffic[index]->position_set(location.x, location.z);
    landscape.applyRoadElevation(traffic[index]);
    traffic[index]->setTarget(target.x, target.z);
    traffic[index]->setTurnCount(0);
    float directionX = location.tangentX * direction;
    float directionZ = location.tangentZ * direction;
    const float directionLength = sqrtf(directionX * directionX + directionZ * directionZ);
    if (directionLength > 0.0001f)
    {
        directionX /= directionLength;
        directionZ /= directionLength;
    }
    traffic[index]->direction.x = directionX;
    traffic[index]->direction.y = directionZ;
    traffic[index]->setFacingDirection(directionX, directionZ);
    traffic[index]->is_visible = true;
}

bool PicoGTA::canBeKilled(const Entity *entity) const
{
    if (!entity)
        return false;
    for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
        if (traffic[i] == entity)
            return true;
    for (int i = 0; i < PICO_GTA_PERSON_COUNT; ++i)
        if (people[i] == entity)
            return true;
    return false;
}

void PicoGTA::respawnKilled(Entity *entity)
{
    if (!entity)
        return;
    entity->state = ENTITY_IDLE;
    entity->health = entity->max_health;
    for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
        if (traffic[i] == entity)
        {
            spawnTraffic(i);
            return;
        }
    for (int i = 0; i < PICO_GTA_PERSON_COUNT; ++i)
        if (people[i] == entity)
        {
            spawnPerson(i);
            return;
        }
}

void PicoGTA::spawnPerson(int index)
{
    if (index < 0 || index >= PICO_GTA_PERSON_COUNT || !people[index] || !player)
        return;

    PicoGTAPedestrian *person = people[index];
    const float offset = (float)cityMap.nextRandom(41) - 20.0f;
    int direction = cityMap.nextRandom(2) == 0 ? -1 : 1;
    const int roll = (int)cityMap.nextRandom(4);
    const float edge = PicoGTALandscape::WORLD_HALF - 4.0f;
    const float spacing = PicoGTALandscape::ROAD_SPACING;
    int axis = 0;
    int line = 0;
    float along = 0.0f;
    float sidewalk = 0.0f;
    if (roll < 2)
    {
        axis = 0;
        line = cityMap.gridIndex(player->position.x, PicoGTALandscape::ROAD_SPACING,
                                 CITY_GRID_LIMIT);
        sidewalk = roll == 0 ? -PicoGTALandscape::SIDEWALK_OFFSET
                             : PicoGTALandscape::SIDEWALK_OFFSET;
        along = clampFloat(player->position.y + offset, -edge, edge);
    }
    else
    {
        axis = 1;
        line = cityMap.gridIndex(player->position.y, PicoGTALandscape::ROAD_SPACING,
                                 CITY_GRID_LIMIT);
        sidewalk = roll == 2 ? -PicoGTALandscape::SIDEWALK_OFFSET
                             : PicoGTALandscape::SIDEWALK_OFFSET;
        along = clampFloat(player->position.x + offset, -edge, edge);
    }

    PicoGTARoadLocation location;
    if (!landscape.sampleRoad(axis, line, along, sidewalk, location))
        return;
    float targetAlong = direction > 0
                            ? ceilf(along / spacing) * spacing
                            : floorf(along / spacing) * spacing;
    if (targetAlong < -edge || targetAlong > edge)
    {
        direction = -direction;
        targetAlong = direction > 0
                          ? ceilf(along / spacing) * spacing
                          : floorf(along / spacing) * spacing;
    }
    PicoGTARoadLocation target;
    if (!landscape.sampleRoad(axis, line, targetAlong, sidewalk, target))
        return;

    person->position_set(location.x, location.z);
    landscape.applyRoadElevation(person);
    float directionX = location.tangentX * direction;
    float directionZ = location.tangentZ * direction;
    const float directionLength = sqrtf(directionX * directionX + directionZ * directionZ);
    if (directionLength > 0.0001f)
    {
        directionX /= directionLength;
        directionZ /= directionLength;
    }
    person->setDirection(directionX, directionZ);
    person->setTarget(target.x, target.z);
    person->setLeg(0);
    person->setTurnCount(0);
    person->resetCollisionState();
    person->set3DSpriteRotation(
        atan2f(directionZ, directionX) - cityPi * 0.5f);
    person->is_visible = true;
}

void PicoGTA::spawnWeapon(int index)
{
    if (index < 0 || index >= PICO_GTA_WEAPON_TYPE_COUNT ||
        !weapons[index] || !player)
        return;
    PicoGTAWeapon *weapon = weapons[index];
    const float offset = (float)cityMap.nextRandom(41) - 20.0f;
    const int roll = (int)cityMap.nextRandom(4);
    const float edge = PicoGTALandscape::WORLD_HALF - 4.0f;
    int axis = 0;
    int line = 0;
    float along = 0.0f;
    float sidewalk = 0.0f;
    if (roll < 2)
    {
        axis = 0;
        line = cityMap.gridIndex(player->position.x, PicoGTALandscape::ROAD_SPACING,
                                 CITY_GRID_LIMIT);
        sidewalk = roll == 0 ? -PicoGTALandscape::SIDEWALK_OFFSET
                             : PicoGTALandscape::SIDEWALK_OFFSET;
        along = clampFloat(player->position.y + offset, -edge, edge);
    }
    else
    {
        axis = 1;
        line = cityMap.gridIndex(player->position.y, PicoGTALandscape::ROAD_SPACING,
                                 CITY_GRID_LIMIT);
        sidewalk = roll == 2 ? -PicoGTALandscape::SIDEWALK_OFFSET
                             : PicoGTALandscape::SIDEWALK_OFFSET;
        along = clampFloat(player->position.x + offset, -edge, edge);
    }
    PicoGTARoadLocation location;
    if (!landscape.sampleRoad(axis, line, along, sidewalk, location))
        return;
    weapon->position_set(location.x, location.z);
    landscape.applyRoadElevation(weapon);
    weapon->direction.x = location.tangentX;
    weapon->direction.y = location.tangentZ;
    weapon->direction.z = 0.0f;
    weapon->is_visible = true;
}

void PicoGTA::equipWeapon(PicoGTAWeapon *weapon)
{
    if (!weapon || weapon->isHeld() || !player || inCar)
        return;
    if (equippedWeapon && equippedWeapon != weapon)
    {
        equippedWeapon->setHeld(false);
        equippedWeapon->position_set(
            player->position.x - player->direction.x * 4.0f,
            player->position.y - player->direction.y * 4.0f);
        landscape.applyRoadElevation(equippedWeapon);
        equippedWeapon->updateAABB();
    }
    const bool wasTouched = weapon->isTouched();
    weapon->setHeld(true);
    equippedWeapon = weapon;
    // Close third-person view (as in Ghouls) so the held weapon renders
    // in front of the player instead of from behind.
    updateEquippedWeapon(player);
    weapon->updateAABB();
    if (!wasTouched)
        increaseWeaponAmmo();
    char notice[32];
    snprintf(notice, sizeof(notice), "Picked up %s!", weapon->getName());
    setMessage(notice, 120);
}

void PicoGTA::increaseWeaponAmmo()
{
    if (!equippedWeapon || !player)
        return;
    uint16_t ammoToAdd = 0;
    switch (equippedWeapon->getWeaponType())
    {
    case PICO_GTA_WEAPON_ASSAULT_RIFLE:
        ammoToAdd = (uint16_t)player->level;
        break;
    case PICO_GTA_WEAPON_SUBMACHINE_GUN:
        if (player->level >= 2)
            ammoToAdd = (uint16_t)player->level / 2;
        break;
    default:
        break;
    }
    equippedWeapon->addMaxAmmo(ammoToAdd);
    equippedWeapon->addAmmo(ammoToAdd);
}

void PicoGTA::updateEquippedWeapon(PicoGTAPlayer *activePlayer)
{
    if (!equippedWeapon || !activePlayer)
        return;
    equippedWeapon->is_visible = true;
    // Behind the player, as in Ghouls: the weapon renders between the
    // close camera and the (hidden) player. Height is raised to eye
    // level (2.2) so it stays on screen.
    equippedWeapon->position_set(
        activePlayer->position.x - activePlayer->direction.x * 0.7f,
        activePlayer->position.y - activePlayer->direction.y * 0.7f);
    equippedWeapon->position.z = activePlayer->position.z + 1.6f;
    // Restore the sprite type so the player render (HUD) is reached
    // this frame; PicoGTAPlayer::render disables it again for the
    // sprite draw, as in Ghouls.
    activePlayer->sprite_3d_type = SPRITE_3D_CUSTOM;
    equippedWeapon->direction.x = activePlayer->direction.x;
    equippedWeapon->direction.y = activePlayer->direction.y;
    equippedWeapon->direction.z = 0.0f;
    equippedWeapon->plane = activePlayer->plane;
    equippedWeapon->set3DSpriteRotation(
        atan2f(activePlayer->direction.x, -activePlayer->direction.y));
}

void PicoGTA::updatePlayer(PicoGTAPlayer *activePlayer, Game *game)
{
    if (!activePlayer || !game || multiplayerView != VIEW_GAME)
        return;

    updateMessage();
    if (wasInputPressed(INPUT_KEY_CENTER))
    {
        if (!inCar && equippedWeapon && equippedWeapon->canFire() &&
            game->current_level)
            equippedWeapon->fire(game->current_level, this);
        else
            toggleCar(activePlayer);
    }
    if (inCar)
        driveCar(activePlayer, game);
    else
        walkPlayer(activePlayer, game);
    landscape.applyRoadElevation(activePlayer);
    Camera *camera = game->getCamera();
    if (camera)
        camera->height = cameraBaseHeight + activePlayer->position.z;
    if (inCar)
        syncPlayerCar(activePlayer);
    updateEquippedWeapon(activePlayer);
    landscape.update(activePlayer);
}

void PicoGTA::walkPlayer(PicoGTAPlayer *activePlayer, Game *game)
{
    const int input = game->input;
    // Engine camera follows player direction as heading
    float aim_x = activePlayer->direction.x;
    float aim_y = activePlayer->direction.y;
    float aim_length = sqrtf(aim_x * aim_x + aim_y * aim_y);
    if (aim_length >= 0.001f)
    {
        aim_x /= aim_length;
        aim_y /= aim_length;
    }
    else
    {
        aim_x = 0.0f;
        aim_y = 1.0f;
    }

    const int prevWalkKey = lastWalkKey;
    lastWalkKey = input;

    // One rotation queued per key press
    if (input == INPUT_KEY_LEFT && prevWalkKey != INPUT_KEY_LEFT)
        walkAimPending += walkTurn;
    else if (input == INPUT_KEY_RIGHT && prevWalkKey != INPUT_KEY_RIGHT)
        walkAimPending -= walkTurn;

    auto turnAim = [&](float angle)
    {
        const float c = cosf(angle);
        const float s = sinf(angle);
        const float new_x = aim_x * c + aim_y * s;
        const float new_y = -aim_x * s + aim_y * c;
        aim_x = new_x;
        aim_y = new_y;
    };

    // A fresh down press turns the player around; the camera swings after them.
    // Held keys arrive with small gaps, so a longer gap marks a new press.
    const bool newDown = input == INPUT_KEY_DOWN && frameClock - lastDownFrame > 3;
    if (input == INPUT_KEY_DOWN)
        lastDownFrame = frameClock;
    if (newDown)
    {
        turnAim(walkAimPending);
        walkAimPending = cityPi;
        walkBackHeading = atan2f(-aim_y, -aim_x);
        walkReversing = true;
    }
    else if (input == INPUT_KEY_UP || input == INPUT_KEY_LEFT ||
             input == INPUT_KEY_RIGHT)
    {
        walkReversing = false;
    }

    // Moving forward ends the smoothing: finish the queued turn immediately
    const float stepLerp = walkReversing ? 0.4f : turnLerp;
    const float delta =
        input == INPUT_KEY_UP ? walkAimPending : walkAimPending * stepLerp;
    walkAimPending -= delta;
    if (delta != 0.0f)
        turnAim(delta);
    if (walkReversing && absoluteFloat(walkAimPending) < 0.02f)
        walkReversing = false;

    // Facing and walking use the same direction the camera looks along
    const float viewHeading = atan2f(aim_y, aim_x);
    const float coastHeading = walkReversing ? walkBackHeading : viewHeading;

    float movementHeading = coastHeading;
    if (input == INPUT_KEY_UP)
    {
        speed = minFloat(walkSpeed, speed + walkAccel);
        movementHeading = viewHeading;
    }
    else if (input == INPUT_KEY_DOWN && !walkReversing)
    {
        speed = minFloat(walkSpeed, speed + walkAccel);
        movementHeading = walkBackHeading;
    }
    else
    {
        // Down held mid-swing falls through here: no walking until the camera finishes turning
        if (speed > 0.0f)
            speed = maxFloat(0.0f, speed - walkFriction);
        else
            speed = minFloat(0.0f, speed + walkFriction);
    }
    heading = movementHeading;
    const float dx = cosf(movementHeading);
    const float dz = sinf(movementHeading);
    const float oldX = activePlayer->position.x;
    const float oldZ = activePlayer->position.y;
    const float grade = landscape.roadGradeAt(oldX, oldZ, dx, dz);
    const float movementSpeed = speed * clampFloat(1.0f - grade * 0.25f, 0.85f, 1.15f);
    const float nextX = oldX + dx * movementSpeed;
    const float nextZ = oldZ + dz * movementSpeed;
    if (!landscape.blocked(nextX, nextZ, false, oldX, oldZ) &&
        !carBlocked(nextX, nextZ, PICO_GTA_TRAFFIC_COUNT))
    {
        activePlayer->position_set(nextX, nextZ);
    }
    else
    {
        if (!landscape.blocked(nextX, oldZ, false, oldX, oldZ) &&
            !carBlocked(nextX, oldZ, PICO_GTA_TRAFFIC_COUNT))
            activePlayer->position_set(nextX, oldZ);
        else if (!landscape.blocked(oldX, nextZ, false, oldX, oldZ) &&
                 !carBlocked(oldX, nextZ, PICO_GTA_TRAFFIC_COUNT))
            activePlayer->position_set(oldX, nextZ);
        speed *= 0.25f;
    }

    // PicoGTAPlayer direction drives the camera heading
    activePlayer->direction.x = aim_x;
    activePlayer->direction.y = aim_y;
    activePlayer->set3DSpriteRotation(heading - cityPi * 0.5f);
    updateCameraDistance();
}

void PicoGTA::driveCar(PicoGTAPlayer *activePlayer, Game *game)
{
    const int input = game->input;
    // Engine camera follows player direction as heading
    float aim_x = activePlayer->direction.x;
    float aim_y = activePlayer->direction.y;
    float aim_length = sqrtf(aim_x * aim_x + aim_y * aim_y);
    if (aim_length >= 0.001f)
    {
        aim_x /= aim_length;
        aim_y /= aim_length;
    }
    else
    {
        aim_x = 0.0f;
        aim_y = 1.0f;
    }

    const int prevWalkKey = lastWalkKey;
    lastWalkKey = input;

    // One rotation queued per key press
    if (input == INPUT_KEY_LEFT && prevWalkKey != INPUT_KEY_LEFT)
        walkAimPending += walkTurn;
    else if (input == INPUT_KEY_RIGHT && prevWalkKey != INPUT_KEY_RIGHT)
        walkAimPending -= walkTurn;

    // Moving ends the smoothing: finish the queued turn immediately
    const bool finishTurn = input == INPUT_KEY_UP || input == INPUT_KEY_DOWN;
    float delta = finishTurn ? walkAimPending : walkAimPending * turnLerp;
    walkAimPending -= delta;
    if (delta != 0.0f)
    {
        float cos_delta = cosf(delta);
        float sin_delta = sinf(delta);
        float new_x = aim_x * cos_delta + aim_y * sin_delta;
        float new_y = -aim_x * sin_delta + aim_y * cos_delta;
        activePlayer->direction.x = new_x;
        activePlayer->direction.y = new_y;
        aim_x = new_x;
        aim_y = new_y;
    }

    if (input == INPUT_KEY_UP)
        speed += carAccel;
    else if (input == INPUT_KEY_DOWN)
        speed -= carBrake;
    else if (speed > 0.0f)
        speed = maxFloat(0.0f, speed - carFriction);
    else
        speed = minFloat(0.0f, speed + carFriction);

    // Ease heading toward camera aim
    float targetHeading = atan2f(aim_y, aim_x);
    float deltaH = targetHeading - heading;
    while (deltaH > cityPi)
        deltaH -= cityPi * 2.0f;
    while (deltaH < -cityPi)
        deltaH += cityPi * 2.0f;
    heading += deltaH * turnLerp;
    speed = clampFloat(speed, carMaxReverse, carMaxSpeed);
    const float dx = cosf(heading);
    const float dz = sinf(heading);
    const float oldX = activePlayer->position.x;
    const float oldZ = activePlayer->position.y;
    const float travelDirection = speed < 0.0f ? -1.0f : 1.0f;
    const float grade = landscape.roadGradeAt(
        oldX, oldZ, dx * travelDirection, dz * travelDirection);
    float movementSpeed =
        speed * clampFloat(1.0f - grade * 0.25f, 0.85f, 1.15f);
    // Yellow: slow down. Red blocks below; green keeps full speed.
    if (playerLightIsYellow(oldX, oldZ, dx, dz))
        movementSpeed *= 0.45f;
    const float nextX = oldX + dx * movementSpeed;
    const float nextZ = oldZ + dz * movementSpeed;
    if (!landscape.blocked(nextX, nextZ, true, oldX, oldZ) &&
        !carBlocked(nextX, nextZ, PICO_GTA_TRAFFIC_COUNT) &&
        !playerLightIsRed(nextX, nextZ, dx, dz))
    {
        activePlayer->position_set(nextX, nextZ);
    }
    else
    {
        if (!landscape.blocked(nextX, oldZ, true, oldX, oldZ) &&
            !carBlocked(nextX, oldZ, PICO_GTA_TRAFFIC_COUNT) &&
            !playerLightIsRed(nextX, oldZ, dx, dz))
            activePlayer->position_set(nextX, oldZ);
        else if (!landscape.blocked(oldX, nextZ, true, oldX, oldZ) &&
                 !carBlocked(oldX, nextZ, PICO_GTA_TRAFFIC_COUNT) &&
                 !playerLightIsRed(oldX, nextZ, dx, dz))
            activePlayer->position_set(oldX, nextZ);
        speed *= 0.25f;
    }

    // PicoGTAPlayer direction drives the camera heading
    activePlayer->direction.x = aim_x;
    activePlayer->direction.y = aim_y;
    activePlayer->plane.x = -0.72f;
    activePlayer->plane.y = 0.0f;
    activePlayer->set3DSpriteRotation(atan2f(dz, dx) - cityPi * 0.5f);
    updateCameraDistance();
}

void PicoGTA::toggleCar(PicoGTAPlayer *activePlayer)
{
    if (!activePlayer || !playerCar)
        return;
    if (inCar)
    {
        inCar = false;
        const float dx = playerCar->direction.x;
        const float dz = playerCar->direction.y;
        const float clearance = PicoGTALandscape::WALKER_RADIUS + 0.1f;
        const float end = PicoGTAVehicle::VEHICLE_LENGTH * 0.5f + clearance;
        const float side = PicoGTAVehicle::VEHICLE_WIDTH * 0.5f + clearance;
        const float exits[4][2] = {{-dx * end, -dz * end}, {dz * side, -dx * side}, {-dz * side, dx * side}, {dx * end, dz * end}};
        bool foundExit = false;
        for (const float *offset : exits)
        {
            const float x = playerCar->position.x + offset[0];
            const float z = playerCar->position.y + offset[1];
            if (!landscape.blocked(x, z, false, playerCar->position.x, playerCar->position.y) &&
                !carBlocked(x, z, -1))
            {
                activePlayer->position_set(x, z);
                foundExit = true;
                break;
            }
        }
        if (!foundExit)
        {
            inCar = true;
            setMessage("Exit blocked", 60);
            return;
        }
        speed = 0.0f;
        activePlayer->is_visible = true;
        activePlayer->set3DSpriteRotation(
            atan2f(sinf(heading), cosf(heading)) - cityPi * 0.5f);
        playerCar->is_visible = true;
        setMessage("Walk mode", 60);
    }
    else
    {
        const float reach = PicoGTAVehicle::VEHICLE_LENGTH * 0.5f + 1.0f;
        if (absoluteFloat(activePlayer->position.x - playerCar->position.x) > reach ||
            absoluteFloat(activePlayer->position.y - playerCar->position.y) > reach)
        {
            // too far from car
            return;
        }
        inCar = true;
        speed = 0.0f;
        activePlayer->is_visible = false;
        playerCar->is_visible = true;
        setMessage("Drive mode", 60);
    }
}

void PicoGTA::syncPlayerCar(PicoGTAPlayer *activePlayer)
{
    if (!activePlayer || !playerCar)
        return;
    const float dx = cosf(heading);
    const float dz = sinf(heading);
    playerCar->position_set(activePlayer->position);
    playerCar->direction.x = dx;
    playerCar->direction.y = dz;
    playerCar->plane.x = -0.72f;
    playerCar->plane.y = 0.0f;
    playerCar->setFacingDirection(dx, dz);
}

void PicoGTA::updateCameraDistance()
{
    Game *game = getGame();
    if (!game || !player || !game->getCamera())
        return;
    game->getCamera()->distance =
        landscape.insideBuilding(player->position.x, player->position.y)
            ? cameraIndoorDistance
        : hasEquippedWeapon() ? 2.0f
                              : cameraDistance;
}

void PicoGTA::tickWorld()
{
    if (!player)
        return;

    // Mirror hot pooled entities into their world records so tracking and
    // the future cold tier always read a fresh position and heading.
    for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
    {
        PicoGTAVehicle *car = traffic[i];
        if (!car)
            continue;
        const uint16_t slot = (uint16_t)(world.vehicleBase + i);
        world.storePosition(slot, car->position.x, car->position.y);
        world.setHeading(slot, car->direction.x, car->direction.y);
    }
    for (int i = 0; i < PICO_GTA_PERSON_COUNT; ++i)
    {
        PicoGTAPedestrian *person = people[i];
        if (!person)
            continue;
        const uint16_t slot = (uint16_t)(world.personBase + i);
        world.storePosition(slot, person->position.x, person->position.y);
        world.setHeading(slot, person->getDirectionX(), person->getDirectionZ());
    }

    // Parked car: FOV only.
    if (playerCar && !inCar)
    {
        const float reach = PicoGTALandscape::CITY_FIELD_OF_VIEW +
                            PicoGTALandscape::CHUNK_LAG + 12.0f;
        playerCar->is_visible = absoluteFloat(playerCar->position.x - player->position.x) <= reach &&
                                absoluteFloat(playerCar->position.y - player->position.y) <= reach;
    }

    world.tickCold(frameClock, PicoGTALandscape::WORLD_HALF - 4.0f);

    // When a pooled vehicle or person is recycled far from the player, try to
    // pull it toward a nearby cold record of the same subtype instead. This
    // reuses the existing pooled entity and its shared assets; the cold record
    // is released once the entity has absorbed its position.
    recyclePoolEntities();

    tickColdSpawner();

    placeTrafficLights();
}

void PicoGTA::recyclePoolEntities()
{
    // For each pooled entity far enough from the player to recycle, try to
    // reposition it onto a nearby cold record of the same subtype instead of
    // spawning it at random. This makes cold records feed real traffic and
    // pedestrians when the player moves toward them. The pooled object and its
    // shared assets are reused in place; no constructors/destructors run.
    const float edge = PicoGTALandscape::WORLD_HALF - 4.0f;
    for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
    {
        PicoGTAVehicle *car = traffic[i];
        if (!car)
            continue;
        const float dx = absoluteFloat(car->position.x - player->position.x);
        const float dz = absoluteFloat(car->position.y - player->position.y);
        if (dx <= recycleDistance && dz <= recycleDistance)
            continue; // still near enough to keep ticking normally
        const uint16_t slot = world.findNearbyCold(
            PICO_GTA_WORLD_SUBTYPE_VEHICLE, player->position.x,
            player->position.y, recycleDistance, edge);
        if (slot != 0xFFFF)
        {
            float x = 0.0f;
            float z = 0.0f;
            world.readPosition(slot, x, z);
            // Absorb the record position; re-derive axis/line/direction
            // and a fresh target from it, so a stale target behind the
            // car can never send it straight through an intersection.
            const int axis = absoluteFloat(car->direction.x) >=
                                     absoluteFloat(car->direction.y)
                                 ? 1
                                 : 0;
            const int line = (int)roundf(
                (axis == 0 ? x : z) / PicoGTALandscape::ROAD_SPACING);
            const int direction =
                (axis == 0 ? car->direction.y : car->direction.x) >= 0.0f ? 1 : -1;
            const float along = axis == 0 ? z : x;
            const float spacing = PicoGTALandscape::ROAD_SPACING;
            float targetAlong = direction > 0
                                    ? ceilf(along / spacing) * spacing
                                    : floorf(along / spacing) * spacing;
            if (targetAlong < -edge || targetAlong > edge)
            {
                targetAlong = direction > 0
                                  ? floorf(along / spacing) * spacing
                                  : ceilf(along / spacing) * spacing;
            }
            PicoGTARoadLocation target;
            if (landscape.sampleRoad(axis, line, targetAlong,
                                     trafficLaneOffset(axis, direction), target))
            {
                car->position_set(x, z);
                landscape.applyRoadElevation(car);
                car->setTrafficState(i, axis, line, direction,
                                     car->getTrafficSpeed() > 0.0f
                                         ? car->getTrafficSpeed()
                                         : trafficSpeed);
                car->setTarget(target.x, target.z);
                world.releaseGeneric(slot);
                world.setHeading((uint16_t)(world.vehicleBase + i),
                                 car->direction.x, car->direction.y);
            }
        }
        // If no nearby record, fall through to the normal spawn path below,
        // where updateTraffic sees the entity is still out of bounds and calls
        // spawnTraffic with fresh axis/line/target state.
    }
    for (int i = 0; i < PICO_GTA_PERSON_COUNT; ++i)
    {
        PicoGTAPedestrian *person = people[i];
        if (!person)
            continue;
        const float dx = absoluteFloat(person->position.x - player->position.x);
        const float dz = absoluteFloat(person->position.y - player->position.y);
        if (dx <= recycleDistance && dz <= recycleDistance)
            continue;
        const uint16_t slot = world.findNearbyCold(
            PICO_GTA_WORLD_SUBTYPE_PEDESTRIAN, player->position.x,
            player->position.y, recycleDistance, edge);
        if (slot != 0xFFFF)
        {
            float x = 0.0f;
            float z = 0.0f;
            world.readPosition(slot, x, z);
            int blocker = -1;
            if (!landscape.blocked(x, z, false, person->position.x,
                                   person->position.y) &&
                !personBlocked(x, z, i, person->position.x, person->position.y,
                               blocker))
            {
                person->position_set(x, z);
                landscape.applyRoadElevation(person);
                world.releaseGeneric(slot);
                world.setHeading((uint16_t)(world.personBase + i),
                                 person->getDirectionX(), person->getDirectionZ());
            }
        }
    }
}

// Fills entity-less generic world slots with distant cold items so the world
// has traffic/pedestrian activity outside the FOV. Records are data-only:
// they hold no entities and no asset pointers, so spawning them never
// touches the refcounted shared models, outfit textures, or vehicle
// textureSources. Promotion reuses the existing pools in place, which never
// constructs or destroys either.
void PicoGTA::tickColdSpawner()
{
    const float halfLimit = PicoGTALandscape::WORLD_HALF - 4.0f;
    const float innerRadius =
        PicoGTALandscape::CITY_FIELD_OF_VIEW * 0.5f + trafficSpawnRange;
    if (frameClock < nextColdSpawnFrame)
        return;
    nextColdSpawnFrame = frameClock + 4;
    if (world.genericOccupancy >= PICO_GTA_WORLD_GENERIC_MAX || !player)
        return;

    // Alternate subtypes; try a few road-grid positions per attempt and keep
    // the first that is outside the FOV, inside the world, and road-valid.
    // Parity alone is unbalanced over time (each spawn flips the parity), so
    // derive it from the frame instead.
    const uint8_t subtype = (uint8_t)(((frameClock >> 2) & 1) ? PICO_GTA_WORLD_SUBTYPE_VEHICLE
                                                              : PICO_GTA_WORLD_SUBTYPE_PEDESTRIAN);
    for (int attempt = 0; attempt < 4; ++attempt)
    {
        const int axis = (int)cityMap.nextRandom(2);
        const int line = (int)cityMap.gridIndex(
            axis == 0 ? player->position.x : player->position.y,
            PicoGTALandscape::ROAD_SPACING, CITY_GRID_LIMIT);
        const float edge = halfLimit;
        // Spawn on a parallel road line well away from the player so records
        // do not pop into existence inside the visible area.
        float along = player->position.y +
                      (float)cityMap.nextRandom(2 * (int)halfLimit + 1) - halfLimit;
        if (axis == 1)
            along = player->position.x +
                    (float)cityMap.nextRandom(2 * (int)halfLimit + 1) - halfLimit;
        along = clampFloat(along, -edge, edge);
        const float offset = absoluteFloat(along - (axis == 0 ? player->position.y
                                                              : player->position.x));
        if (offset < innerRadius)
            continue;

        PicoGTARoadLocation location;
        if (subtype == PICO_GTA_WORLD_SUBTYPE_PEDESTRIAN)
        {
            const float side = cityMap.nextRandom(2) == 0
                                   ? -PicoGTALandscape::SIDEWALK_OFFSET
                                   : PicoGTALandscape::SIDEWALK_OFFSET;
            const int dir = cityMap.nextRandom(2) == 0 ? 1 : -1;
            if (!landscape.sampleRoad(axis, line, along, side, location))
                continue;
            world.spawnGeneric(subtype, location.x, location.z,
                               location.tangentX * dir, location.tangentZ * dir);
        }
        else
        {
            const int dir = cityMap.nextRandom(2) == 0 ? 1 : -1;
            const float lane = trafficLaneOffset(axis, dir);
            if (!landscape.sampleRoad(axis, line, along, lane, location))
                continue;
            world.spawnGeneric(subtype, location.x, location.z,
                               location.tangentX * dir, location.tangentZ * dir);
        }
        return;
    }
}

void PicoGTA::updateTraffic(PicoGTAVehicle *car)
{
    if (!car || !player)
        return;
    const int index = car->getTrafficIndex();
    if (index < 0 || index >= PICO_GTA_TRAFFIC_COUNT)
        return;

    int axis = car->getTrafficAxis();
    int line = car->getTrafficLine();
    int direction = car->getTrafficDirection();
    if ((axis != 0 && axis != 1) || direction == 0)
    {
        spawnTraffic(index);
        return;
    }
    direction = direction > 0 ? 1 : -1;
    const float trafficSpeed = car->getTrafficSpeed();
    const float spacing = PicoGTALandscape::ROAD_SPACING;
    const float edge = PicoGTALandscape::WORLD_HALF - 4.0f;
    const float oldX = car->position.x;
    const float oldZ = car->position.y;
    float along = axis == 0 ? oldZ : oldX;
    float lane = trafficLaneOffset(axis, direction);
    PicoGTARoadLocation current;
    if (!landscape.sampleRoad(axis, line, along, lane, current))
    {
        spawnTraffic(index);
        return;
    }

    // Grace first: creep/push may separate.
    // Opposite-direction never counts.
    bool overlapped = false;
    for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
    {
        PicoGTAVehicle *other = traffic[i];
        if (i == index || !other || !other->is_visible)
            continue;
        const bool otherAlongX = other->getTrafficAxis() == 1;
        const float collisionX =
            (axis == 1 ? PicoGTAVehicle::VEHICLE_LENGTH : PicoGTAVehicle::VEHICLE_WIDTH) * 0.5f +
            (otherAlongX ? PicoGTAVehicle::VEHICLE_LENGTH : PicoGTAVehicle::VEHICLE_WIDTH) * 0.5f;
        const float collisionZ =
            (axis == 1 ? PicoGTAVehicle::VEHICLE_WIDTH : PicoGTAVehicle::VEHICLE_LENGTH) * 0.5f +
            (otherAlongX ? PicoGTAVehicle::VEHICLE_WIDTH : PicoGTAVehicle::VEHICLE_LENGTH) * 0.5f;
        if (absoluteFloat(oldX - other->position.x) < collisionX &&
            absoluteFloat(oldZ - other->position.y) < collisionZ &&
            (other->getTrafficAxis() != axis ||
             (other->getTrafficLine() == line &&
              other->getTrafficDirection() == direction)))
        {
            overlapped = true;
            break;
        }
    }
    if (overlapped)
    {
        car->setStuckFrames(car->getStuckFrames() + 1);
        if (car->getStuckFrames() >= PICO_GTA_TRAFFIC_CRASH_GRACE_FRAMES)
        {
            for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
            {
                if (i != index && traffic[i] && traffic[i]->is_visible &&
                    absoluteFloat(oldX - traffic[i]->position.x) < PicoGTAVehicle::VEHICLE_LENGTH &&
                    absoluteFloat(oldZ - traffic[i]->position.y) < PicoGTAVehicle::VEHICLE_LENGTH)
                {
                    traffic[i]->setStuckFrames(0);
                    spawnTraffic(i);
                }
            }
            car->setStuckFrames(0);
            spawnTraffic(index);
            return;
        }
    }
    else
    {
        car->setStuckFrames(0);
    }

    float directionX = current.tangentX * direction;
    float directionZ = current.tangentZ * direction;
    const float directionLength = sqrtf(directionX * directionX + directionZ * directionZ);
    if (directionLength > 0.0001f)
    {
        directionX /= directionLength;
        directionZ /= directionLength;
    }
    const float grade = landscape.roadGradeAt(oldX, oldZ, directionX, directionZ);
    float cruiseStep =
        trafficSpeed * clampFloat(1.0f - grade * 0.25f, 0.85f, 1.15f);
    PicoGTARoadLocation next;
    float targetAlong = axis == 0 ? car->end_position.y : car->end_position.x;
    // Yellow: slow down instead of stopping. Red stops at the stop
    // line below; green keeps full speed. All vehicles, including police.
    if (trafficLightState(axis, line, targetAlong) ==
            PICO_GTA_TRAFFIC_LIGHT_YELLOW &&
        (float)direction * (targetAlong - along) > 0.0f &&
        (float)direction * (targetAlong - along) < 12.0f)
        cruiseStep *= 0.45f;
    float nextAlong = along;
    bool canMove = landscape.sampleRoad(axis, line, along + direction * cruiseStep, lane, next) &&
                   !landscape.blocked(next.x, next.z, true, oldX, oldZ) &&
                   !carBlocked(next.x, next.z, index, axis, line, direction);
    if (canMove)
    {
        nextAlong = along + direction * cruiseStep;
    }
    else
    {
        // Creep own lane only.
        float lo = 0.0f;
        float hi = cruiseStep;
        for (int attempt = 0; attempt < 5; ++attempt)
        {
            const float mid = (lo + hi) * 0.5f;
            if (landscape.sampleRoad(axis, line, along + direction * mid, lane, next) &&
                !landscape.blocked(next.x, next.z, true, oldX, oldZ) &&
                !carBlocked(next.x, next.z, index, axis, line, direction))
            {
                lo = mid;
            }
            else
            {
                hi = mid;
            }
        }
        nextAlong = along + direction * lo;
        if (lo <= 0.0001f)
        {
            // Push ahead car one step.
            PicoGTARoadLocation probe;
            const bool sampled = landscape.sampleRoad(axis, line,
                                                      along + direction * cruiseStep,
                                                      lane, probe);
            const int ahead = sampled
                                  ? trafficAheadBlocker(probe.x, probe.z,
                                                        index, axis, line,
                                                        direction)
                                  : -1;
            if (ahead >= 0 && traffic[ahead] && traffic[ahead]->is_visible)
            {
                PicoGTAVehicle *front = traffic[ahead];
                const int frontAxis = front->getTrafficAxis();
                const int frontLine = front->getTrafficLine();
                const int frontDirection = front->getTrafficDirection();
                const float frontAlong = frontAxis == 0 ? front->position.y
                                                        : front->position.x;
                const float frontLane = trafficLaneOffset(frontAxis, frontDirection);
                PicoGTARoadLocation pushTarget;
                float frontStopAlong = 0.0f;
                const bool frontStops = front->getTrafficSpeed() > 0.0f &&
                                        trafficLightStop(frontAxis, frontLine,
                                                         frontAlong,
                                                         frontAxis == 0 ? front->end_position.y
                                                                        : front->end_position.x,
                                                         frontDirection, frontStopAlong);
                if (!frontStops &&
                    landscape.sampleRoad(frontAxis, frontLine,
                                         frontAlong + frontDirection *
                                                          front->getTrafficSpeed(),
                                         frontLane, pushTarget) &&
                    !landscape.blocked(pushTarget.x, pushTarget.z, true,
                                       front->position.x, front->position.y) &&
                    !carBlocked(pushTarget.x, pushTarget.z, ahead,
                                frontAxis, frontLine, frontDirection))
                {
                    front->position_set(pushTarget.x, pushTarget.z);
                    landscape.applyRoadElevation(front);
                    front->setStuckFrames(0);
                }
            }
            if (ahead >= 0)
            {
                // Pushed (or push failed): stay this frame.
                nextAlong = along;
                if (!landscape.sampleRoad(axis, line, nextAlong, lane, next))
                {
                    spawnTraffic(index);
                    return;
                }
                car->setStuckFrames(0);
            }
            else
            {
                // T-bone: yield, back up.
                const int blocker = landscape.sampleRoad(axis, line,
                                                         along + direction * cruiseStep,
                                                         lane, probe)
                                        ? trafficCarBlocker(probe.x, probe.z,
                                                            index, axis, line,
                                                            direction)
                                        : -1;
                if (blocker >= 0)
                {
                    // Back up up to car length.
                    float backLo = 0.0f;
                    float backHi = PicoGTAVehicle::VEHICLE_LENGTH;
                    for (int attempt = 0; attempt < 5; ++attempt)
                    {
                        const float mid = (backLo + backHi) * 0.5f;
                        if (landscape.sampleRoad(axis, line,
                                                 along - direction * mid, lane, next) &&
                            !landscape.blocked(next.x, next.z, true, oldX, oldZ) &&
                            !carBlocked(next.x, next.z, index, axis, line, direction))
                        {
                            backLo = mid;
                        }
                        else
                        {
                            backHi = mid;
                        }
                    }
                    nextAlong = along - direction * backLo;
                    if (!landscape.sampleRoad(axis, line, nextAlong, lane, next))
                    {
                        spawnTraffic(index);
                        return;
                    }
                    if (backLo <= 0.0001f)
                    {
                        // Deadlock: crash after grace.
                        // Don't double-count overlap.
                        if (!overlapped)
                        {
                            car->setStuckFrames(car->getStuckFrames() + 1);
                        }
                        if (car->getStuckFrames() >= PICO_GTA_TRAFFIC_CRASH_GRACE_FRAMES &&
                            traffic[blocker])
                        {
                            spawnTraffic(index);
                            spawnTraffic(blocker);
                            return;
                        }
                    }
                    else
                    {
                        car->setStuckFrames(0);
                    }
                }
                else
                {
                    // Wait in place.
                    nextAlong = along;
                    if (!landscape.sampleRoad(axis, line, nextAlong, lane, next))
                    {
                        spawnTraffic(index);
                        return;
                    }
                    car->setStuckFrames(0);
                }
            }
        }
    }

    {
        float stopAlong = 0.0f;
        if (trafficLightStop(axis, line, along, targetAlong, direction, stopAlong))
        {
            // Hold: clamp to the stop line, and when already at/past it,
            // do not advance at all (min/max would still move a car that
            // is already beyond the line toward the centre).
            if (direction > 0)
            {
                if (nextAlong > stopAlong)
                    nextAlong = stopAlong;
                if (along >= stopAlong)
                    nextAlong = along;
            }
            else
            {
                if (nextAlong < stopAlong)
                    nextAlong = stopAlong;
                if (along <= stopAlong)
                    nextAlong = along;
            }
            if (nextAlong == along)
                car->setStuckFrames(0);
            if (!landscape.sampleRoad(axis, line, nextAlong, lane, next))
            {
                spawnTraffic(index);
                return;
            }
        }
    }

    if (canMove)
    {
        const bool reached = direction > 0
                                 ? nextAlong >= targetAlong - 0.001f
                                 : nextAlong <= targetAlong + 0.001f;
        if (reached)
        {
            nextAlong = targetAlong;
            const int intersection = (int)roundf(nextAlong / spacing);
            const uint32_t roll =
                cityMap.cellHash(index, car->getTurnCount(), axis == 0 ? 5 : 11);
            // 0 = straight, 1 = right, 2 = left (no U-turns).
            const int choice = (int)(roll % 3);
            int newAxis = axis;
            int newLine = line;
            int newDirection = direction;
            float newAlong = nextAlong;
            float newTargetAlong = nextAlong;
            if (choice == 0)
            {
                newTargetAlong = (intersection + newDirection) * spacing;
                if (newTargetAlong < -edge || newTargetAlong > edge)
                {
                    // No straight road ahead: take a side road instead.
                    newDirection = direction;
                    if (axis == 0)
                    {
                        newAxis = 1;
                        newLine = intersection;
                        newAlong = line * spacing;
                    }
                    else
                    {
                        newAxis = 0;
                        newLine = intersection;
                        newAlong = line * spacing;
                    }
                    newTargetAlong = (line + newDirection) * spacing;
                    if (newTargetAlong < -edge || newTargetAlong > edge)
                    {
                        newDirection = -newDirection;
                        newTargetAlong = (line + newDirection) * spacing;
                    }
                }
            }
            else
            {
                newDirection = choice == 2 ? direction : -newDirection;
                if (axis == 0)
                {
                    newAxis = 1;
                    newLine = intersection;
                    newAlong = line * spacing;
                }
                else
                {
                    newAxis = 0;
                    newLine = intersection;
                    newAlong = line * spacing;
                }
                newTargetAlong = (line + newDirection) * spacing;
                if (newTargetAlong < -edge || newTargetAlong > edge)
                {
                    newDirection = -newDirection;
                    newTargetAlong = (line + newDirection) * spacing;
                }
            }

            axis = newAxis;
            line = newLine;
            direction = newDirection;
            along = newAlong;
            lane = trafficLaneOffset(axis, direction);
            if (!landscape.sampleRoad(axis, line, along, lane, next))
            {
                spawnTraffic(index);
                return;
            }

            PicoGTARoadLocation target;
            if (!landscape.sampleRoad(axis, line, newTargetAlong, lane, target))
            {
                spawnTraffic(index);
                return;
            }
            targetAlong = newTargetAlong;
            car->setTarget(target.x, target.z);
            car->setTurnCount(car->getTurnCount() + 1);
        }
        else
        {
            along = nextAlong;
        }
    }

    if (absoluteFloat(next.x - oldX) > 0.001f || absoluteFloat(next.z - oldZ) > 0.001f)
    {
        car->setStuckFrames(0);
    }
    car->setTrafficState(index, axis, line, direction, trafficSpeed);
    car->position_set(next.x, next.z);
    landscape.applyRoadElevation(car);

    PicoGTARoadLocation facing;
    const float facingAlong = axis == 0 ? car->position.y : car->position.x;
    if (!landscape.sampleRoad(axis, line, facingAlong, lane, facing))
        facing = next;
    directionX = facing.tangentX * direction;
    directionZ = facing.tangentZ * direction;
    const float facingLength = sqrtf(directionX * directionX + directionZ * directionZ);
    if (facingLength > 0.0001f)
    {
        directionX /= facingLength;
        directionZ /= facingLength;
    }
    car->direction.x = directionX;
    car->direction.y = directionZ;
    car->plane.x = -0.72f;
    car->plane.y = 0.0f;
    car->setFacingDirection(directionX, directionZ);

    const float offsetX = absoluteFloat(car->position.x - player->position.x);
    const float offsetZ = absoluteFloat(car->position.y - player->position.y);
    if (offsetX > recycleDistance || offsetZ > recycleDistance ||
        car->position.x < -edge || car->position.x > edge ||
        car->position.y < -edge || car->position.y > edge)
    {
        spawnTraffic(index);
    }
    else if (offsetX > PicoGTALandscape::CITY_FIELD_OF_VIEW + PicoGTALandscape::CHUNK_LAG + 12.0f ||
             offsetZ > PicoGTALandscape::CITY_FIELD_OF_VIEW + PicoGTALandscape::CHUNK_LAG + 12.0f)
    {
        car->is_visible = false;
    }
    else
    {
        car->is_visible = true;
    }
}

void PicoGTA::updatePerson(PicoGTAPedestrian *person)
{
    if (!person || !player)
        return;
    const int index = person->getIndex();
    if (index < 0 || index >= PICO_GTA_PERSON_COUNT)
        return;

    float directionX = person->getDirectionX();
    float directionZ = person->getDirectionZ();
    const bool vertical = absoluteFloat(directionZ) >= absoluteFloat(directionX);
    const float speed = person->getWalkSpeed();
    const float positionX = person->position.x;
    const float positionZ = person->position.y;
    const float tx = person->end_position.x;
    const float tz = person->end_position.y;
    bool sidestepping = person->isSidestepping();
    float forwardStep = speed;
    // Follow the pedestrian ahead on the same sidewalk: match their
    // (slower) speed instead of sidestepping, keeping a gap.
    if (!sidestepping)
    {
        const float rightX0 = directionZ;
        const float rightZ0 = -directionX;
        float nearestAhead = 0.0f;
        float leaderSpeed = speed;
        bool hasLeader = false;
        for (int i = 0; i < PICO_GTA_PERSON_COUNT; ++i)
        {
            PicoGTAPedestrian *other = people[i];
            if (!other || i == index || !other->is_visible)
                continue;
            const float relX = other->position.x - positionX;
            const float relZ = other->position.y - positionZ;
            const float sameDirection =
                directionX * other->getDirectionX() +
                directionZ * other->getDirectionZ();
            const float ahead = relX * directionX + relZ * directionZ;
            const float lateral = absoluteFloat(relX * rightX0 + relZ * rightZ0);
            if (sameDirection > 0.5f && ahead > 0.0f && ahead <= 2.5f &&
                lateral <= 1.5f && (!hasLeader || ahead < nearestAhead))
            {
                hasLeader = true;
                nearestAhead = ahead;
                leaderSpeed = other->getWalkSpeed();
            }
        }
        if (hasLeader && leaderSpeed < speed)
        {
            forwardStep = leaderSpeed;
            const float gapStep = nearestAhead - 0.85f;
            if (gapStep < forwardStep)
                forwardStep = gapStep > 0.0f ? gapStep : 0.0f;
        }
    }
    if (sidestepping)
    {
        const float remaining = vertical
                                    ? absoluteFloat(tz - positionZ)
                                    : absoluteFloat(tx - positionX);
        if (remaining <= 0.0f)
        {
            // Reached: cancel sidestep.
            person->cancelSidestep();
            sidestepping = false;
        }
        else if (remaining < forwardStep)
            forwardStep = remaining;
    }

    const int roadAxis = vertical ? 0 : 1;
    const float roadAlong = vertical ? positionZ : positionX;
    // Derive the road line from the target, not the current position:
    // a sidestep across a road line would flip the line and make the
    // sidewalk lane jump to a different road, looking like rapid
    // side-stepping. The target side is stable for the whole leg.
    const float targetAcross = vertical ? tx : tz;
    int roadLine = (int)roundf(targetAcross / PicoGTALandscape::ROAD_SPACING);
    if (roadLine < -PicoGTAMap::ROAD_GRID_LIMIT)
        roadLine = -PicoGTAMap::ROAD_GRID_LIMIT;
    else if (roadLine > PicoGTAMap::ROAD_GRID_LIMIT)
        roadLine = PicoGTAMap::ROAD_GRID_LIMIT;
    const float roadDirection =
        (vertical ? directionZ : directionX) >= 0.0f ? 1.0f : -1.0f;
    float sidewalkLane = 0.0f;
    PicoGTARoadLocation pathNext;
    bool pathStepValid = false;
    // Always follow the sidewalk lane, even while sidestepping, so the
    // pedestrian can return to the sidewalk instead of walking in the street.
    const bool followsRoad = true;
    if (followsRoad)
    {
        PicoGTARoadLocation center;
        if (landscape.sampleRoad(roadAxis, roadLine, roadAlong, 0.0f, center))
        {
            // Keep the sidewalk side fixed: picking the side from the
            // current position flips the lane whenever a sidestep crosses
            // the centre, and the resulting path drags the pedestrian
            // into the street. Use the target's side instead.
            const float targetCross =
                vertical ? tx - center.x : tz - center.z;
            sidewalkLane = targetCross >= 0.0f
                               ? PicoGTALandscape::SIDEWALK_OFFSET
                               : -PicoGTALandscape::SIDEWALK_OFFSET;
            PicoGTARoadLocation currentPath;
            if (landscape.sampleRoad(roadAxis, roadLine, roadAlong,
                                     sidewalkLane, currentPath))
            {
                directionX = currentPath.tangentX * roadDirection;
                directionZ = currentPath.tangentZ * roadDirection;
                const float directionLength =
                    sqrtf(directionX * directionX + directionZ * directionZ);
                if (directionLength > 0.0001f)
                {
                    directionX /= directionLength;
                    directionZ /= directionLength;
                }
                person->setDirection(directionX, directionZ);
                const float nextAlong = roadAlong + roadDirection * forwardStep;
                pathStepValid = landscape.sampleRoad(
                    roadAxis, roadLine, nextAlong, sidewalkLane, pathNext);
            }
        }
    }

    float stepX = directionX * forwardStep;
    float stepZ = directionZ * forwardStep;
    float sidestepChange = 0.0f;
    const float rightX = directionZ;
    const float rightZ = -directionX;
    if (followsRoad && pathStepValid)
    {
        stepX = pathNext.x - positionX;
        stepZ = pathNext.z - positionZ;
    }
    // On-sidewalk check: unless sidestepping, the pedestrian must be
    // on the sidewalk lane. Use the lane point itself as the step
    // (not just a lateral tweak), so bend drift cannot accumulate.
    if (!sidestepping && followsRoad && pathStepValid)
    {
        PicoGTARoadLocation laneNow;
        if (landscape.sampleRoad(roadAxis, roadLine, roadAlong,
                                 sidewalkLane, laneNow))
        {
            const float lateral = vertical
                                      ? laneNow.x - positionX
                                      : laneNow.z - positionZ;
            if (absoluteFloat(lateral) > 0.05f)
            {
                stepX = laneNow.x - positionX;
                stepZ = laneNow.z - positionZ;
            }
        }
    }
    const float sidestepDistance = 1.75f;
    const int sidestepSide = person->getSidestepSide();
    if (sidestepping)
    {
        const float offset = person->getSidestepOffset();
        if (offset < sidestepDistance)
        {
            sidestepChange = speed < sidestepDistance - offset
                                 ? speed
                                 : sidestepDistance - offset;
            // Diagonal out-step.
            // Fallbacks: lateral, then flip.
            const float diagX = positionX + directionX * forwardStep + sidestepSide * rightX * sidestepChange;
            const float diagZ = positionZ + directionZ * forwardStep + sidestepSide * rightZ * sidestepChange;
            int outBlocker = -1;
            if (!landscape.blocked(diagX, diagZ, false, positionX, positionZ) &&
                !personBlocked(diagX, diagZ, index, positionX, positionZ, outBlocker))
            {
                stepX = directionX * forwardStep + sidestepSide * rightX * sidestepChange;
                stepZ = directionZ * forwardStep + sidestepSide * rightZ * sidestepChange;
            }
            else
            {
                const float latX = positionX + sidestepSide * rightX * sidestepChange;
                const float latZ = positionZ + sidestepSide * rightZ * sidestepChange;
                if (!landscape.blocked(latX, latZ, false, positionX, positionZ) &&
                    !personBlocked(latX, latZ, index, positionX, positionZ, outBlocker))
                {
                    stepX = sidestepSide * rightX * sidestepChange;
                    stepZ = sidestepSide * rightZ * sidestepChange;
                }
                else
                {
                    // Do not flip the side mid-sidestep: flipping makes
                    // the next frame undo this step and oscillate.
                    // Stay in place; the blocker will clear or the
                    // return phase will take over.
                    stepX = 0.0f;
                    stepZ = 0.0f;
                }
            }
        }
        else
        {
            const float returnAmount = speed < offset ? speed : offset;
            const float diagX = positionX + directionX * forwardStep - sidestepSide * rightX * returnAmount;
            const float diagZ = positionZ + directionZ * forwardStep - sidestepSide * rightZ * returnAmount;
            int returnBlocker = -1;
            if (!landscape.blocked(diagX, diagZ, false, positionX, positionZ) &&
                !personBlocked(diagX, diagZ, index, positionX, positionZ, returnBlocker))
            {
                sidestepChange = -returnAmount;
                stepX = directionX * forwardStep + sidestepSide * rightX * sidestepChange;
                stepZ = directionZ * forwardStep + sidestepSide * rightZ * sidestepChange;
            }
            else if (followsRoad && pathStepValid)
            {
                // Return to the sidewalk lane point itself.
                sidestepChange = -returnAmount;
                PicoGTARoadLocation laneNow;
                if (landscape.sampleRoad(roadAxis, roadLine, roadAlong,
                                         sidewalkLane, laneNow))
                {
                    stepX = laneNow.x - positionX;
                    stepZ = laneNow.z - positionZ;
                }
                else
                {
                    stepX = 0.0f;
                    stepZ = 0.0f;
                }
            }
            else
            {
                // Diagonal blocked: step back.
                const float backX = positionX - sidestepSide * rightX * returnAmount;
                const float backZ = positionZ - sidestepSide * rightZ * returnAmount;
                int backBlocker = -1;
                if (!landscape.blocked(backX, backZ, false, positionX, positionZ) &&
                    !personBlocked(backX, backZ, index, positionX, positionZ, backBlocker))
                {
                    sidestepChange = -returnAmount;
                    stepX = -sidestepSide * rightX * returnAmount;
                    stepZ = -sidestepSide * rightZ * returnAmount;
                }
                else
                {
                    // Still stuck: decrement the offset anyway so the
                    // pedestrian eventually returns instead of staying
                    // sidestepped forever.
                    sidestepChange = -returnAmount;
                    stepX = 0.0f;
                    stepZ = 0.0f;
                }
            }
        }
    }

    float x = positionX + stepX;
    float z = positionZ + stepZ;

    // Sidestep return: only finish the leg once the offset is fully
    // back on the sidewalk line.
    if (sidestepping && person->getSidestepOffset() + sidestepChange <= 0.0f)
        person->cancelSidestep();

    const bool reached = !sidestepping &&
                         (vertical
                              ? ((directionZ > 0.0f && z >= tz) ||
                                 (directionZ < 0.0f && z <= tz))
                              : ((directionX > 0.0f && x >= tx) ||
                                 (directionX < 0.0f && x <= tx)));
    if (reached && followsRoad)
    {
        PicoGTARoadLocation endpoint;
        const float targetAlong = vertical ? tz : tx;
        if (landscape.sampleRoad(roadAxis, roadLine, targetAlong,
                                 sidewalkLane, endpoint))
        {
            x = endpoint.x;
            z = endpoint.z;
        }
    }

    if (reached)
    {
        float ndx = directionX;
        float ndz = directionZ;
        float nx = x;
        float nz = z;
        int nleg = 0;
        const float edge = PicoGTALandscape::WORLD_HALF - 4.0f;
        const float spacing = PicoGTALandscape::ROAD_SPACING;
        if (person->getLeg() == 1)
        {
            // crossing leg finished; begin new walking leg on the
            // sidewalk (offset, not the road centre).
            const int side = (int)(cityMap.cellHash(index, person->getTurnCount(), 9) % 2) == 0
                                 ? -1
                                 : 1;
            if (vertical)
            {
                const int v = (int)(x / spacing + (x > 0.0f ? 0.5f : -0.5f));
                ndx = (float)side;
                ndz = 0.0f;
                nx = (v + side) * spacing +
                     (float)side * PicoGTALandscape::SIDEWALK_OFFSET;
            }
            else
            {
                const int w = (int)(z / spacing + (z > 0.0f ? 0.5f : -0.5f));
                ndz = (float)side;
                ndx = 0.0f;
                nz = (w + side) * spacing +
                     (float)side * PicoGTALandscape::SIDEWALK_OFFSET;
            }
            if (nx < -edge || nx > edge || nz < -edge || nz > edge)
            {
                ndx = -ndx;
                ndz = -ndz;
                if (vertical)
                {
                    const int v = (int)(x / spacing + (x > 0.0f ? 0.5f : -0.5f));
                    nx = (v - side) * spacing -
                         (float)side * PicoGTALandscape::SIDEWALK_OFFSET;
                }
                else
                {
                    const int w = (int)(z / spacing + (z > 0.0f ? 0.5f : -0.5f));
                    nz = (w - side) * spacing -
                         (float)side * PicoGTALandscape::SIDEWALK_OFFSET;
                }
            }
        }
        else if (vertical)
        {
            // reached intersection; pick next leg for this person
            const uint32_t roll = cityMap.cellHash(index, person->getTurnCount(), 5);
            const int choice = (int)(roll % 4);
            const int w = (int)(z / spacing + (z > 0.0f ? 0.5f : -0.5f));
            if (choice == 1 || choice == 2)
            {
                // turn: cross to perpendicular sidewalk
                const int side = choice == 1 ? 1 : -1;
                ndz = (float)side;
                nz = w * spacing + side * PicoGTALandscape::SIDEWALK_OFFSET;
                nleg = 1;
            }
            else
            {
                const int aheadSign = directionZ >= 0.0f ? 1 : -1;
                const int ahead = choice == 0 ? aheadSign : -aheadSign;
                ndz = (float)ahead;
                nz = (w + ahead) * spacing;
                if (nz < -edge || nz > edge)
                {
                    ndz = -directionZ;
                    nz = (w - aheadSign) * spacing;
                }
            }
        }
        else
        {
            // reached intersection; pick next leg for this person
            const uint32_t roll = cityMap.cellHash(index, person->getTurnCount(), 11);
            const int choice = (int)(roll % 4);
            const int v = (int)(x / spacing + (x > 0.0f ? 0.5f : -0.5f));
            if (choice == 1 || choice == 2)
            {
                // turn: cross to perpendicular sidewalk
                const int side = choice == 1 ? 1 : -1;
                ndx = (float)side;
                ndz = 0.0f;
                nx = v * spacing + side * PicoGTALandscape::SIDEWALK_OFFSET;
                nleg = 1;
            }
            else
            {
                const int aheadSign = directionX >= 0.0f ? 1 : -1;
                const int ahead = choice == 0 ? aheadSign : -aheadSign;
                ndx = (float)ahead;
                nx = (v + ahead) * spacing;
                if (nx < -edge || nx > edge)
                {
                    ndx = -directionX;
                    nx = (v - aheadSign) * spacing;
                }
            }
        }

        // Intended spot must be free of other pedestrians (and not
        // blocked) before committing to the new leg.
        int freeBlocker = -1;
        const bool spotFree = !landscape.blocked(nx, nz, false, positionX,
                                                 positionZ) &&
                              !personBlocked(nx, nz, index, positionX, positionZ, freeBlocker);
        if (!spotFree)
        {
            // Wait in place; keep the current leg.
            return;
        }
        person->setDirection(ndx, ndz);
        person->setTarget(nx, nz);
        person->setLeg(nleg);
        person->setTurnCount(person->getTurnCount() + 1);
        person->set3DSpriteRotation(atan2f(ndz, ndx) - cityPi * 0.5f);
    }

    int blockingPerson = -1;
    const bool blockedNow = landscape.blocked(x, z, false, positionX, positionZ);
    const bool personBlockedNow =
        personBlocked(x, z, index, positionX, positionZ, blockingPerson);
    if (blockedNow || personBlockedNow)
    {
        if (blockingPerson >= 0)
        {
            const float rightX = directionZ;
            const float rightZ = -directionX;
            int dummy = -1;
            if (!sidestepping)
            {
                // Persistent sidestep, sidewalk side first.
                const int preferred = sidewalkSideSign(positionX, positionZ,
                                                       directionX, directionZ);
                const int firstSign = preferred;
                const int secondSign = -preferred;
                // Lateral fallback if both blocked.
                const float diagFirstX = positionX + directionX * forwardStep +
                                         firstSign * rightX * speed;
                const float diagFirstZ = positionZ + directionZ * forwardStep +
                                         firstSign * rightZ * speed;
                if (!landscape.blocked(diagFirstX, diagFirstZ, false,
                                       positionX, positionZ) &&
                    !personBlocked(diagFirstX, diagFirstZ, index,
                                   positionX, positionZ, dummy))
                {
                    person->startSidestep();
                    person->setSidestepSide(firstSign);
                    person->setSidestepOffset(speed);
                    person->position_set(diagFirstX, diagFirstZ);
                    landscape.applyRoadElevation(person);
                    return;
                }
                const float diagSecondX = positionX + directionX * forwardStep +
                                          secondSign * rightX * speed;
                const float diagSecondZ = positionZ + directionZ * forwardStep +
                                          secondSign * rightZ * speed;
                if (!landscape.blocked(diagSecondX, diagSecondZ, false,
                                       positionX, positionZ) &&
                    !personBlocked(diagSecondX, diagSecondZ, index,
                                   positionX, positionZ, dummy))
                {
                    person->startSidestep();
                    person->setSidestepSide(secondSign);
                    person->setSidestepOffset(speed);
                    person->position_set(diagSecondX, diagSecondZ);
                    landscape.applyRoadElevation(person);
                    return;
                }
                const float latFirstX = positionX + firstSign * rightX * speed;
                const float latFirstZ = positionZ + firstSign * rightZ * speed;
                if (!landscape.blocked(latFirstX, latFirstZ, false,
                                       positionX, positionZ) &&
                    !personBlocked(latFirstX, latFirstZ, index,
                                   positionX, positionZ, dummy))
                {
                    person->startSidestep();
                    person->setSidestepSide(firstSign);
                    person->setSidestepOffset(speed);
                    person->position_set(latFirstX, latFirstZ);
                    landscape.applyRoadElevation(person);
                    return;
                }
                const float latSecondX = positionX + secondSign * rightX * speed;
                const float latSecondZ = positionZ + secondSign * rightZ * speed;
                if (!landscape.blocked(latSecondX, latSecondZ, false,
                                       positionX, positionZ) &&
                    !personBlocked(latSecondX, latSecondZ, index,
                                   positionX, positionZ, dummy))
                {
                    person->startSidestep();
                    person->setSidestepSide(secondSign);
                    person->setSidestepOffset(speed);
                    person->position_set(latSecondX, latSecondZ);
                    landscape.applyRoadElevation(person);
                    return;
                }
            }
            else if (person->getSidestepOffset() >= sidestepDistance)
            {
                // Return blocked: step back.
                const float backX = positionX - sidestepSide * rightX * speed;
                const float backZ = positionZ - sidestepSide * rightZ * speed;
                if (!landscape.blocked(backX, backZ, false, positionX, positionZ) &&
                    !personBlocked(backX, backZ, index, positionX, positionZ, dummy))
                {
                    person->setSidestepOffset(person->getSidestepOffset() - speed);
                    person->position_set(backX, backZ);
                    landscape.applyRoadElevation(person);
                    return;
                }
            }
            // All dodge blocked: step backward.
            const float backX = positionX - directionX * speed;
            const float backZ = positionZ - directionZ * speed;
            if (!landscape.blocked(backX, backZ, false, positionX, positionZ) &&
                !personBlocked(backX, backZ, index, positionX, positionZ, dummy))
            {
                person->cancelSidestep();
                person->position_set(backX, backZ);
                landscape.applyRoadElevation(person);
            }
            return;
        }
        // Building or car block: enter a persistent sidestep, choosing
        // the side whose diagonal step is clear first so progress is
        // made instead of re-hitting the same blocked candidate. The
        // sidestep state then carries the walker past the blocker.
        const float rightX = directionZ;
        const float rightZ = -directionX;
        int dummy = -1;
        const int firstSign = sidewalkSideSign(positionX, positionZ,
                                               directionX, directionZ);
        const int secondSign = -firstSign;
        const float diagRightX = positionX + directionX * forwardStep +
                                 firstSign * rightX * speed;
        const float diagRightZ = positionZ + directionZ * forwardStep + rightZ * speed;
        if (!landscape.blocked(diagRightX, diagRightZ, false,
                               positionX, positionZ) &&
            !personBlocked(diagRightX, diagRightZ, index,
                           positionX, positionZ, dummy))
        {
            person->startSidestep();
            person->setSidestepSide(firstSign);
            person->setSidestepOffset(speed);
            person->position_set(diagRightX, diagRightZ);
            landscape.applyRoadElevation(person);
            return;
        }
        const float diagLeftX = positionX + directionX * forwardStep +
                                secondSign * rightX * speed;
        const float diagLeftZ = positionZ + directionZ * forwardStep +
                                secondSign * rightZ * speed;
        if (!landscape.blocked(diagLeftX, diagLeftZ, false,
                               positionX, positionZ) &&
            !personBlocked(diagLeftX, diagLeftZ, index,
                           positionX, positionZ, dummy))
        {
            person->startSidestep();
            person->setSidestepSide(secondSign);
            person->setSidestepOffset(speed);
            person->position_set(diagLeftX, diagLeftZ);
            landscape.applyRoadElevation(person);
            return;
        }
        const float tryFirstX = positionX + firstSign * rightX * speed;
        const float tryFirstZ = positionZ + firstSign * rightZ * speed;
        if (!landscape.blocked(tryFirstX, tryFirstZ, false,
                               positionX, positionZ) &&
            !personBlocked(tryFirstX, tryFirstZ, index,
                           positionX, positionZ, dummy))
        {
            person->position_set(tryFirstX, tryFirstZ);
            landscape.applyRoadElevation(person);
            return;
        }
        const float trySecondX = positionX + secondSign * rightX * speed;
        const float trySecondZ = positionZ + secondSign * rightZ * speed;
        if (!landscape.blocked(trySecondX, trySecondZ, false,
                               positionX, positionZ) &&
            !personBlocked(trySecondX, trySecondZ, index,
                           positionX, positionZ, dummy))
        {
            person->position_set(trySecondX, trySecondZ);
            landscape.applyRoadElevation(person);
            return;
        }
        person->cancelSidestep();
        person->keepOnSidewalk();
        return;
    }

    person->position_set(x, z);
    landscape.applyRoadElevation(person);
    if (followsRoad && pathStepValid && !reached && !sidestepping)
    {
        directionX = pathNext.tangentX * roadDirection;
        directionZ = pathNext.tangentZ * roadDirection;
        const float directionLength =
            sqrtf(directionX * directionX + directionZ * directionZ);
        if (directionLength > 0.0001f)
        {
            directionX /= directionLength;
            directionZ /= directionLength;
        }
        person->setDirection(directionX, directionZ);
        person->set3DSpriteRotation(
            atan2f(directionZ, directionX) - cityPi * 0.5f);
    }
    if (sidestepping)
        person->setSidestepOffset(person->getSidestepOffset() + sidestepChange);

    const float offsetX = absoluteFloat(x - player->position.x);
    const float offsetZ = absoluteFloat(z - player->position.y);
    const float edge = PicoGTALandscape::WORLD_HALF - 4.0f;
    if (offsetX > recycleDistance || offsetZ > recycleDistance ||
        x < -edge || x > edge || z < -edge || z > edge)
    {
        spawnPerson(index);
        return;
    }
    if (offsetX > PicoGTALandscape::CITY_FIELD_OF_VIEW + PicoGTALandscape::CHUNK_LAG + 12.0f ||
        offsetZ > PicoGTALandscape::CITY_FIELD_OF_VIEW + PicoGTALandscape::CHUNK_LAG + 12.0f)
    {
        person->is_visible = false;
        return;
    }
    person->is_visible =
        !landscape.crossesBuilding(player->position.x, player->position.y, x, z);
}

void PicoGTA::updateMessage()
{
    if (messageTimer > 0)
    {
        --messageTimer;
        if (messageTimer == 0)
            message[0] = '\0';
    }
}

void PicoGTA::setMessage(const char *text, int frames)
{
    copyText(message, sizeof(message), text);
    messageTimer = frames > 0 ? frames : 0;
}

void PicoGTA::drawBackground(Draw *canvas)
{
    if (!canvas)
        return;
    const Vector size = canvas->getDisplaySize();
    const int width = (int)size.x;
    const int height = (int)size.y;
    const int horizon = (int)(height * 0.52f);
    const int roofBand = scaleY(canvas, 2.0f);
    uint16_t sky = PicoGTALandscape::COLOR_SKY;
    float darkness = 0.0f;
    if (gameTime)
    {
        sky = gameTime->getSkyColor();
        darkness = gameTime->getDarkness();
    }
    drawFillRect(canvas, 0, 0, width, horizon, sky);
    drawFillRect(canvas, 0, horizon, width, height - horizon,
                 PicoGTABlendRGB565(PicoGTALandscape::COLOR_GROUND, PicoGTALandscape::COLOR_BLACK, darkness * 0.55f));
    drawFillRect(canvas, 0, horizon - roofBand, width, roofBand,
                 PicoGTABlendRGB565(PicoGTALandscape::COLOR_ROOF, PicoGTALandscape::COLOR_BLACK, darkness * 0.35f));
}

// Project a convex footprint onto the ground. Clip in camera space before
// converting to display coordinates so nearby shadows stay inside the frame.
void PicoGTA::drawGroundShadow(Draw *canvas, const Camera &camera, const Vector &light,
                               float x, float z, float ground, float halfX, float halfZ, float height) const
{
    const float shiftX = -height * light.x / light.y;
    const float shiftZ = -height * light.z / light.y;
    const float w = shiftX < 0 ? -halfX : halfX;
    const float d = shiftZ < 0 ? -halfZ : halfZ;
    const float corners[6][2] = {{-w, -d}, {w, -d}, {w + shiftX, -d + shiftZ}, {w + shiftX, d + shiftZ}, {-w + shiftX, d + shiftZ}, {-w, d}};

    // Each clipping plane can add one vertex to the six (side, depth) pairs.
    float buffers[2][11][2];
    float (*input)[2] = buffers[0];
    float (*output)[2] = buffers[1];
    int count = 6;
    for (int i = 0; i < count; ++i)
    {
        const float wx = x + corners[i][0] - camera.position.x;
        const float wz = z + corners[i][1] - camera.position.y;
        input[i][0] = -camera.direction.y * wx + camera.direction.x * wz;
        input[i][1] = camera.direction.x * wx + camera.direction.y * wz;
    }

    const Vector screen = canvas->getDisplaySize();
    const float midX = screen.x * 0.5f, midY = screen.y * 0.5f;
    const float vertical = (camera.height - ground) * screen.y;
    const float planes[5][3] = {{0, 1, -0.1f}, {screen.y, midX, 0}, {-screen.y, screen.x - 1 - midX, 0}, {0, midY, vertical}, {0, screen.y - 1 - midY, -vertical}};
    for (const float *plane : planes)
    {
        int written = 0;
        const float *prev = input[count - 1];
        float prevDist = prev[0] * plane[0] + prev[1] * plane[1] + plane[2];
        for (int i = 0; i < count; ++i)
        {
            const float *curr = input[i];
            const float dist = curr[0] * plane[0] + curr[1] * plane[1] + plane[2];
            if ((dist < 0 && prevDist > 0) || (dist > 0 && prevDist < 0))
            {
                const float t = prevDist / (prevDist - dist);
                output[written][0] = prev[0] + (curr[0] - prev[0]) * t;
                output[written][1] = prev[1] + (curr[1] - prev[1]) * t;
                ++written;
            }
            if (dist >= 0)
            {
                output[written][0] = curr[0];
                output[written][1] = curr[1];
                ++written;
            }
            prev = curr;
            prevDist = dist;
        }
        if (written < 3)
            return;
        count = written;
        float (*swap)[2] = input;
        input = output;
        output = swap;
    }

    uint16_t px[11], py[11];
    for (int i = 0; i < count; ++i)
    {
        const float sx = midX + screen.y * input[i][0] / input[i][1];
        const float sy = midY + vertical / input[i][1];
        px[i] = (uint16_t)(sx < 0 ? 0 : sx >= screen.x ? screen.x - 1
                                                       : sx);
        py[i] = (uint16_t)(sy < 0 ? 0 : sy >= screen.y ? screen.y - 1
                                                       : sy);
    }
    canvas->fillPolygonAlpha(px, py, count, groundShadowColor, 128);
}

static void addShadowEdge(float x0, float y0, float x1, float y1, int width, int height,
                          int16_t *left, int16_t *right)
{
    int start = (int)ceilf(fminf(y0, y1) - 0.5f);
    int end = (int)ceilf(fmaxf(y0, y1) - 0.5f);
    if (start < 0)
        start = 0;
    if (end > height)
        end = height;
    if (start >= end)
        return;
    const float step = (x1 - x0) / (y1 - y0);
    float edge = x0 + (start + 0.5f - y0) * step;
    for (int row = start; row < end; ++row, edge += step)
    {
        const int x = edge < -1 ? -1 : edge > width ? width
                                                    : (int)edge;
        if (x < left[row])
            left[row] = x;
        if (x > right[row])
            right[row] = x;
    }
}

static void fillShadowRows(Draw *canvas, uint16_t color, int width, int height,
                           const int16_t *left, const int16_t *right)
{
    for (int row = 0; row < height;)
    {
        if (right[row] < 0 || left[row] >= width)
        {
            ++row;
            continue;
        }
        // Consecutive rows with the same edge steps form one trapezoid.
        // Its bottom edge is exclusive in the engine's polygon rasterizer.
        int last = row;
        if (row + 1 < height && left[row + 1] < width && right[row + 1] >= 0)
        {
            const int dxLeft = left[row + 1] - left[row], dxRight = right[row + 1] - right[row];
            do
                ++last;
            while (last + 1 < height && left[last + 1] < width && right[last + 1] >= 0 &&
                   left[last + 1] - left[last] == dxLeft && right[last + 1] - right[last] == dxRight);
        }
        const uint16_t x0 = left[row] < 0 ? 0 : left[row];
        const uint16_t x1 = right[row] >= width ? width - 1 : right[row];
        const uint16_t x2 = right[last] >= width ? width - 1 : right[last];
        const uint16_t x3 = left[last] < 0 ? 0 : left[last];
        const uint16_t y0 = row, y1 = last > row ? last : row + 1;
        uint16_t px[4] = {x0, x1, x2, x3}, py[4] = {y0, y0, y1, y1};
        canvas->fillPolygonAlpha(px, py, 4, color, 128);
        row = y1;
    }
}

void PicoGTA::drawPlayerShadow(Draw *canvas, const Camera &camera, const Vector &light) const
{
    if (!player || !player->is_visible || !player->sprite_3d)
        return;

    const Sprite3D &mesh = *player->sprite_3d;
    const float ground = fminf(player->position.z, PicoGTALandscape::ROAD_HEIGHT);
    const float castX = -light.x / light.y, castZ = -light.z / light.y;
    const Vector screen = canvas->getDisplaySize();
    const int width = static_cast<int>(screen.x);
    const int height = static_cast<int>(screen.y);
    const float vertical = (camera.height - ground) * height;
    const float near = 0.1f;
    // Merge the projected mesh edges into a single silhouette before blending.
    // Two extents per scanline use 1.25 KiB on the PicoCalc.
    int16_t left[ENGINE_LCD_HEIGHT], right[ENGINE_LCD_HEIGHT];
    for (int row = 0; row < height; ++row)
    {
        left[row] = width;
        right[row] = -1;
    }

    const int batchSize = 8;
    Triangle3D faces[batchSize];
    const int total = mesh.getTriangleCount();
    for (int first = 0; first < total; first += batchSize)
    {
        const int count = total - first < batchSize ? total - first : batchSize;
        if (!mesh.getWorldTriangles(first, faces, count))
            continue;
        for (int i = 0; i < count; ++i)
        {
            const Triangle3D &t = faces[i];
            const float xs[3] = {t.x1, t.x2, t.x3};
            const float ys[3] = {t.y1, t.y2, t.y3};
            const float zs[3] = {t.z1, t.z2, t.z3};
            float side[3], depth[3];
            for (int v = 0; v < 3; ++v)
            {
                const float x = xs[v] + (ys[v] - ground) * castX - camera.position.x;
                const float z = zs[v] + (ys[v] - ground) * castZ - camera.position.y;
                side[v] = -camera.direction.y * x + camera.direction.x * z;
                depth[v] = camera.direction.x * x + camera.direction.y * z;
            }
            // Only light-facing triangles contribute edges to the outline.
            if ((side[1] - side[0]) * (depth[2] - depth[0]) <=
                (side[2] - side[0]) * (depth[1] - depth[0]))
                continue;
            for (int v = 0; v < 3; ++v)
            {
                int a = v, b = (v + 1) % 3;
                if (depth[a] > depth[b])
                {
                    a = b;
                    b = v;
                }
                if (depth[b] <= near || depth[a] == depth[b])
                    continue;
                float sideA = side[a], depthA = depth[a];
                if (depthA < near)
                {
                    sideA += (near - depthA) * (side[b] - sideA) / (depth[b] - depthA);
                    depthA = near;
                }
                const float x0 = width * 0.5f + height * sideA / depthA;
                const float x1 = width * 0.5f + height * side[b] / depth[b];
                const float y0 = height * 0.5f + vertical / depthA;
                const float y1 = height * 0.5f + vertical / depth[b];
                addShadowEdge(x0, y0, x1, y1, width, height, left, right);
            }
        }
    }

    fillShadowRows(canvas, groundShadowColor, width, height, left, right);
}

// Clip the actual receiving triangle against a shadow volume. Keeping the
// vertices on the road mesh also handles banks, curbs and hill section seams.
static int clipHillFace(const Vector *input, int count, Vector *output, const float plane[4])
{
    int written = 0;
    Vector prev = input[count - 1];
    float previous = prev.x * plane[0] + prev.y * plane[1] + prev.z * plane[2] + plane[3];
    for (int i = 0; i < count; ++i)
    {
        const Vector &v = input[i];
        const float distance = v.x * plane[0] + v.y * plane[1] + v.z * plane[2] + plane[3];
        if ((distance < 0 && previous > 0) || (distance > 0 && previous < 0))
        {
            const float t = previous / (previous - distance);
            output[written++] = Vector(prev.x + t * (v.x - prev.x), prev.y + t * (v.y - prev.y),
                                       prev.z + t * (v.z - prev.z));
        }
        if (distance >= 0)
            output[written++] = v;
        prev = v;
        previous = distance;
    }
    return written;
}

static void drawHillCast(Draw *canvas, const Camera &camera, const Sprite3D &hill,
                         const Vector &minimum, const Vector &maximum, float castX, float castZ,
                         float x, float z, float ground, float w, float d, float h,
                         const Sprite3D *casterMesh, uint16_t color)
{
    const float top = ground + h;
    const float reachX = top * castX, reachZ = top * castZ;
    const float minX = x - w + fminf(0, reachX), maxX = x + w + fmaxf(0, reachX);
    const float minZ = z - d + fminf(0, reachZ), maxZ = z + d + fmaxf(0, reachZ);
    if (minX > maximum.x || minZ > maximum.z || maxX < minimum.x || maxZ < minimum.z)
        return;

    const Vector screen = canvas->getDisplaySize();
    const Vector overlapMin(fmaxf(minX, minimum.x), minimum.y, fmaxf(minZ, minimum.z));
    const Vector overlapMax(fminf(maxX, maximum.x), fminf(top, maximum.y), fminf(maxZ, maximum.z));
    if (!PicoGTABuildingModels::boundsMayBeVisible(overlapMin, overlapMax, camera.position, camera.direction,
                                                   camera.height, screen, false, Vector()))
        return;

    // In coordinates (x + castX*y, z + castZ*y) a light ray is a single
    // point. X, Z and the direction across the ray bound a box cast exactly.
    // Two additional directions fit the outline to the animated player.
    const float axes[][2] = {{1, 0}, {0, 1}, {-castZ, castX}, {-castZ + 0.4f * castX, castX + 0.4f * castZ}, {-castZ - 0.4f * castX, castX - 0.4f * castZ}};
    const int axisCount = casterMesh ? 5 : 3;
    float low[5], high[5];
    Triangle3D faces[8];
    if (casterMesh)
    {
        for (int j = 0; j < axisCount; ++j)
        {
            low[j] = INFINITY;
            high[j] = -INFINITY;
        }
        const int total = casterMesh->getTriangleCount();
        for (int first = 0; first < total; first += 8)
        {
            const int count = total - first < 8 ? total - first : 8;
            if (!casterMesh->getWorldTriangles(first, faces, count))
                return;
            for (int i = 0; i < count; ++i)
            {
                const Triangle3D &f = faces[i];
                const float xs[] = {f.x1 + castX * f.y1, f.x2 + castX * f.y2, f.x3 + castX * f.y3};
                const float zs[] = {f.z1 + castZ * f.y1, f.z2 + castZ * f.y2, f.z3 + castZ * f.y3};
                for (int v = 0; v < 3; ++v)
                    for (int j = 0; j < axisCount; ++j)
                    {
                        const float s = axes[j][0] * xs[v] + axes[j][1] * zs[v];
                        if (s < low[j])
                            low[j] = s;
                        if (s > high[j])
                            high[j] = s;
                    }
            }
        }
        if (low[0] > high[0])
            return;
    }

    // Top and upstream sides stop the volume at the caster. Clip to the
    // camera near plane before the perspective divide.
    float planes[14][4] = {{0, -1, 0, top},
                           {castX >= 0 ? 1.f : -1.f, 0, 0, w + (castX >= 0 ? -x : x)},
                           {0, 0, castZ >= 0 ? 1.f : -1.f, d + (castZ >= 0 ? -z : z)},
                           {camera.direction.x, 0, camera.direction.y,
                            -camera.direction.x * camera.position.x -
                                camera.direction.y * camera.position.y - 0.1f}};
    int planeCount = 4;
    for (int j = 0; j < axisCount; ++j)
    {
        const float a = axes[j][0], b = axes[j][1], c = a * castX + b * castZ;
        if (!casterMesh)
        {
            const float center = a * x + b * z, extent = fabsf(a) * w + fabsf(b) * d;
            low[j] = center - extent + fminf(c * ground, c * top);
            high[j] = center + extent + fmaxf(c * ground, c * top);
        }
        const float lower[] = {a, c, b, -low[j]}, upper[] = {-a, -c, -b, high[j]};
        memcpy(planes[planeCount++], lower, sizeof(lower));
        memcpy(planes[planeCount++], upper, sizeof(upper));
    }

    const int width = (int)screen.x, height = (int)screen.y;
    int16_t left[ENGINE_LCD_HEIGHT], right[ENGINE_LCD_HEIGHT];
    for (int row = 0; row < height; ++row)
    {
        left[row] = width;
        right[row] = -1;
    }
    // A plane can add at most one vertex to a convex polygon.
    Vector buffers[2][3 + 14];
    const int total = hill.getTriangleCount();
    for (int first = 0; first < total; first += 8)
    {
        const int count = total - first < 8 ? total - first : 8;
        if (!hill.getWorldTriangles(first, faces, count))
            continue;
        for (int i = 0; i < count; ++i)
        {
            const Triangle3D &f = faces[i];
            if ((f.x1 < minX && f.x2 < minX && f.x3 < minX) ||
                (f.x1 > maxX && f.x2 > maxX && f.x3 > maxX) ||
                (f.z1 < minZ && f.z2 < minZ && f.z3 < minZ) ||
                (f.z1 > maxZ && f.z2 > maxZ && f.z3 > maxZ))
                continue;
            Vector *in = buffers[0], *out = buffers[1];
            in[0] = Vector(f.x1, f.y1, f.z1);
            in[1] = Vector(f.x2, f.y2, f.z2);
            in[2] = Vector(f.x3, f.y3, f.z3);
            const Vector ab = in[1] - in[0], ac = in[2] - in[0];
            const Vector normal(ab.y * ac.z - ab.z * ac.y, ab.z * ac.x - ab.x * ac.z,
                                ab.x * ac.y - ab.y * ac.x);
            if (normal.x * (camera.position.x - f.x1) + normal.y * (camera.height - f.y1) +
                    normal.z * (camera.position.y - f.z1) <=
                0)
                continue;
            int n = 3;
            for (int j = 0; j < planeCount && n >= 3; ++j)
            {
                n = clipHillFace(in, n, out, planes[j]);
                Vector *swap = in;
                in = out;
                out = swap;
            }
            if (n < 3)
                continue;
            for (int v = 0; v < n; ++v)
            {
                const float dx = in[v].x - camera.position.x, dz = in[v].z - camera.position.y;
                const float focal = height / (camera.direction.x * dx + camera.direction.y * dz);
                in[v].x = width * 0.5f + focal * (camera.direction.x * dz - camera.direction.y * dx);
                in[v].y = height * 0.5f + focal * (camera.height - in[v].y);
            }
            for (int v = 0, prev = n - 1; v < n; prev = v++)
                addShadowEdge(in[prev].x, in[prev].y, in[v].x, in[v].y, width, height, left, right);
        }
    }
    // The engine rounds projected terrain edges to integer pixels. Require
    // horizontal coverage on both sides before shading a boundary pixel.
    for (int row = 0; row < height - 1; ++row)
    {
        if (left[row] < width && right[row] >= 0)
        {
            ++left[row];
            --right[row];
            if (left[row] > right[row])
                right[row] = -1;
        }
    }
    // Asphalt can be darker than the ambient shadow color. Attenuate each
    // RGB565 channel before blending it with the receiving hill surface.
    const uint16_t tint = (color >> 2) & 0x39e7;
    fillShadowRows(canvas, tint, width, height - 1, left, right);
}

void PicoGTA::drawHillShadows(void *context, Draw *canvas, const Camera &camera,
                              const Sprite3D &hill, const Vector &minimum, const Vector &maximum)
{
    const PicoGTA *city = static_cast<PicoGTA *>(context);
    const Vector &light = city->getGame()->current_level->getLightDirection();
    const HillReceiver receiver = {hill, minimum, maximum};
    city->drawSceneShadows(canvas, camera, light, &receiver);
}

void PicoGTA::drawActorShadow(Draw *canvas, const Camera &camera, const Vector &light,
                              const Entity *actor, const HillReceiver *hill) const
{
    if (!actor || !actor->is_visible)
        return;
    const float dx = absoluteFloat(actor->direction.x);
    const float dz = absoluteFloat(actor->direction.y);
    const float halfX = (dx * actor->size.z + dz * actor->size.x) * 0.5f;
    const float halfZ = (dz * actor->size.z + dx * actor->size.x) * 0.5f;
    const float castX = -light.x / light.y, castZ = -light.z / light.y;
    if (hill)
    {
        // The animated player can extend beyond the collision footprint.
        const float w = actor == player ? (actor->aabb_max.x - actor->aabb_min.x) * 0.5f : halfX;
        const float d = actor == player ? (actor->aabb_max.z - actor->aabb_min.z) * 0.5f : halfZ;
        drawHillCast(canvas, camera, hill->mesh, hill->minimum, hill->maximum, castX, castZ,
                     actor->position.x, actor->position.y, actor->position.z, w, d, actor->size.y,
                     actor == player ? actor->sprite_3d : nullptr, groundShadowColor);
    }
    else if (actor == player)
        drawPlayerShadow(canvas, camera, light);
    else
    {
        const float ground = fminf(actor->position.z, PicoGTALandscape::ROAD_HEIGHT);
        const float drop = actor->position.z - ground;
        drawGroundShadow(canvas, camera, light, actor->position.x + drop * castX,
                         actor->position.y + drop * castZ, ground, halfX, halfZ, actor->size.y);
    }
}

void PicoGTA::drawGroundShadows(Draw *canvas, Game *game)
{
    const Camera &camera = *game->getCamera();
    Level *level = game->current_level;
    const Vector &light = level->getLightDirection();
    if (light.y <= 0.01f)
        return;
    landscape.drawFlatRoads(canvas, game, camera, drawHillShadows, this);
    drawSceneShadows(canvas, camera, light, nullptr);
}

void PicoGTA::drawSceneShadows(Draw *canvas, const Camera &camera, const Vector &light,
                               const HillReceiver *hill) const
{
    for (int i = 0; i < landscape.getBuildingCount(); ++i)
    {
        const PicoGTABuilding &b = *landscape.getBuilding(i);
        if (hill)
            drawHillCast(canvas, camera, hill->mesh, hill->minimum, hill->maximum,
                         -light.x / light.y, -light.z / light.y, b.x, b.z, 0,
                         b.halfWidth, b.halfDepth, b.height, nullptr, groundShadowColor);
        else
            drawGroundShadow(canvas, camera, light, b.x, b.z, 0, b.halfWidth, b.halfDepth, b.height);
    }
    drawActorShadow(canvas, camera, light, player, hill);
    drawActorShadow(canvas, camera, light, playerCar, hill);
    for (const PicoGTAVehicle *car : traffic)
        drawActorShadow(canvas, camera, light, car, hill);
    for (const PicoGTAPedestrian *person : people)
        drawActorShadow(canvas, camera, light, person, hill);
    for (const RemotePlayer &remote : remotePlayers)
    {
        if (remote.active)
        {
            drawActorShadow(canvas, camera, light, remote.player, hill);
            drawActorShadow(canvas, camera, light, remote.car, hill);
        }
    }
}

void PicoGTA::drawHud(Draw *canvas)
{
    if (!canvas || !engine || !player)
        return;
    if (messageTimer > 0 && message[0])
    {
        drawCenteredText(canvas, scaleY(canvas, 3.0f), message,
                         PicoGTALandscape::COLOR_LINE);
    }

    // draw HP, ammo, and XP bars in top right corner
    {
        const Vector screen = canvas->getDisplaySize();
        const int barW = (int)screen.x / 5;
        const int barX = (int)screen.x - scaleX(canvas, 3.0f) - barW;
        const int barStep = (int)screen.y / 30 > 16 ? (int)screen.y / 30 : 16;
        const int barH = barStep - 4;
        const int topY = scaleY(canvas, 3.0f);
        {
            const float hpCur = player->health < 0.0f ? 0.0f
                                                      : (player->health > player->max_health ? player->max_health
                                                                                             : player->health);
            const float hpFrac = player->max_health > 0.0f
                                     ? hpCur / player->max_health
                                     : 0.0f;
            drawFillRect(canvas, barX, topY, barW, barH, PicoGTALandscape::COLOR_BLACK);
            const int hpFill = (int)(hpFrac * (barW - 2));
            if (hpFill > 0 && barH > 2)
                drawFillRect(canvas, barX + 1, topY + 1, hpFill, barH - 2, 0xF800);
        }
        {
            const uint16_t amCur = equippedWeapon ? equippedWeapon->getAmmo() : 0;
            const uint16_t amMax = equippedWeapon ? equippedWeapon->getMaxAmmo() : 0;
            const float amFrac = amMax > 0 ? (float)amCur / amMax : 0.0f;
            const int amY = topY + barStep;
            drawFillRect(canvas, barX, amY, barW, barH, PicoGTALandscape::COLOR_BLACK);
            const int amFill = (int)(amFrac * (barW - 2));
            if (amFill > 0 && barH > 2)
                drawFillRect(canvas, barX + 1, amY + 1, amFill, barH - 2, 0x001F);
        }
        {
            uint32_t xpPrev = 0;
            uint32_t xpNext = 100;
            for (int i = 0; i < 99 && (uint32_t)player->xp >= xpNext; i++)
            {
                xpPrev = xpNext;
                xpNext = (uint32_t)(xpNext * 1.5f);
            }
            const uint32_t xpProg = (uint32_t)player->xp > xpPrev
                                        ? (uint32_t)player->xp - xpPrev
                                        : 0;
            const uint32_t xpSeg = xpNext > xpPrev ? xpNext - xpPrev : 1;
            const float xpFrac = player->level >= 100.0f
                                     ? 1.0f
                                     : (float)xpProg / xpSeg;
            const int xpY = topY + barStep * 2;
            drawFillRect(canvas, barX, xpY, barW, barH, PicoGTALandscape::COLOR_BLACK);
            const int xpFill = (int)(xpFrac * (barW - 2));
            if (xpFill > 0 && barH > 2)
                drawFillRect(canvas, barX + 1, xpY + 1, xpFill, barH - 2,
                             PicoGTALandscape::COLOR_LEAF);
        }
    }
    drawMinimap(canvas);
    if (multiplayerConnectionState == CONNECTION_ACTIVE)
    {
        char label[32];
        snprintf(label, sizeof(label), "ONLINE %d", remotePlayerCount + 1);
        drawText(canvas, scaleX(canvas, 3.0f),
                 scaleY(canvas, 3.0f) + scaleY(canvas, minimapSize) + scaleY(canvas, 2.0f),
                 label, PicoGTALandscape::COLOR_LINE);
    }
}

void PicoGTA::drawMapRoads(Draw *canvas, int left, int top, int size, float centerX,
                           float centerZ, float range, int thickness)
{
    const float step = size / (2.0f * range);
    const float middleX = left + size * 0.5f;
    const float middleZ = top + size * 0.5f;
    auto drawRoadSpan = [&](int x0, int z0, int x1, int z1, uint16_t color)
    {
        const int half = thickness / 2;
        const int xMin = (x0 < x1 ? x0 : x1) - half;
        const int zMin = (z0 < z1 ? z0 : z1) - half;
        const int xMax = (x0 > x1 ? x0 : x1) - half + thickness;
        const int zMax = (z0 > z1 ? z0 : z1) - half + thickness;
        const int x = xMin < left ? left : xMin;
        const int z = zMin < top ? top : zMin;
        const int right = xMax > left + size ? left + size : xMax;
        const int bottom = zMax > top + size ? top + size : zMax;
        if (right > x && bottom > z)
            drawFillRect(canvas, x, z, right - x, bottom - z, color);
    };

    auto drawRoadLine = [&](float x0, float z0, float x1, float z1, uint16_t color)
    {
        int pixelX = (int)roundf(middleX + (x0 - centerX) * step);
        int pixelZ = (int)roundf(middleZ + (z0 - centerZ) * step);
        const int endX = (int)roundf(middleX + (x1 - centerX) * step);
        const int endZ = (int)roundf(middleZ + (z1 - centerZ) * step);
        if (pixelX == endX || pixelZ == endZ)
        {
            drawRoadSpan(pixelX, pixelZ, endX, endZ, color);
            return;
        }
        int deltaX = endX - pixelX;
        int deltaZ = endZ - pixelZ;
        const int stepX = deltaX >= 0 ? 1 : -1;
        const int stepZ = deltaZ >= 0 ? 1 : -1;
        if (deltaX < 0)
            deltaX = -deltaX;
        if (deltaZ < 0)
            deltaZ = -deltaZ;
        int error = deltaX - deltaZ;
        for (;;)
        {
            drawRoadSpan(pixelX, pixelZ, pixelX, pixelZ, color);
            if (pixelX == endX && pixelZ == endZ)
                break;
            const int twiceError = error * 2;
            if (twiceError > -deltaZ)
            {
                error -= deltaZ;
                pixelX += stepX;
            }
            if (twiceError < deltaX)
            {
                error += deltaX;
                pixelZ += stepZ;
            }
        }
    };

    const float spacing = PicoGTALandscape::ROAD_SPACING;
    for (int axis = 0; axis < 2; ++axis)
    {
        const float across = axis == 0 ? centerX : centerZ;
        const float alongCenter = axis == 0 ? centerZ : centerX;
        int firstLine = (int)ceilf(
            (across - range - PicoGTAMap::ROAD_BEND_AMPLITUDE - 4.0f) / spacing);
        int lastLine = (int)floorf(
            (across + range + PicoGTAMap::ROAD_BEND_AMPLITUDE + 4.0f) / spacing);
        if (firstLine < -PicoGTAMap::ROAD_GRID_LIMIT)
            firstLine = -PicoGTAMap::ROAD_GRID_LIMIT;
        if (lastLine > PicoGTAMap::ROAD_GRID_LIMIT)
            lastLine = PicoGTAMap::ROAD_GRID_LIMIT;

        int firstSegment =
            (int)floorf((alongCenter - range) / spacing) - 1;
        int lastSegment =
            (int)floorf((alongCenter + range) / spacing) + 1;
        if (firstSegment < -PicoGTAMap::ROAD_GRID_LIMIT)
            firstSegment = -PicoGTAMap::ROAD_GRID_LIMIT;
        if (lastSegment >= PicoGTAMap::ROAD_GRID_LIMIT)
            lastSegment = PicoGTAMap::ROAD_GRID_LIMIT - 1;

        for (int line = firstLine; line <= lastLine; ++line)
        {
            for (int segment = firstSegment; segment <= lastSegment; ++segment)
            {
                const float start = segment * spacing;
                PicoGTARoadLocation previous;
                if (!landscape.sampleRoad(axis, line, start, 0.0f, previous))
                    continue;
                const int firstStep = previous.type == PicoGTAMap::RoadSegmentType::BEND
                                          ? 1
                                          : PicoGTAMap::ROAD_PROFILE_STEPS - 1;
                for (int stepIndex = firstStep; stepIndex <= PicoGTAMap::ROAD_PROFILE_STEPS; ++stepIndex)
                {
                    const float along =
                        start + spacing * stepIndex / PicoGTAMap::ROAD_PROFILE_STEPS;
                    PicoGTARoadLocation next;
                    if (!landscape.sampleRoad(axis, line, along, 0.0f, next))
                        continue;
                    const uint16_t color =
                        next.type == PicoGTAMap::RoadSegmentType::HILL
                            ? PicoGTALandscape::COLOR_LINE
                            : PicoGTALandscape::COLOR_HORIZON;
                    drawRoadLine(previous.x, previous.z, next.x, next.z, color);
                    previous = next;
                }
            }
        }
    }
}

void PicoGTA::drawCityMap(int left, int top, int size, float centerX, float centerZ, float range)
{
    drawFillRect(draw, left, top, size, size, PicoGTALandscape::COLOR_BLACK);
    const float step = size / (2.0f * range);
    const float west = centerX - range;
    const float north = centerZ - range;
    drawMapRoads(draw, left, top, size, centerX, centerZ, range, maxFloat(1, step * 3));
    const float spacing = PicoGTALandscape::ROAD_SPACING;
    const int limit = PicoGTAMap::ROAD_GRID_LIMIT;
    const int firstCol = clampInt((int)floorf(west / spacing), -limit, limit - 1);
    const int lastCol = clampInt((int)floorf((centerX + range) / spacing), -limit, limit - 1);
    const int firstRow = clampInt((int)floorf(north / spacing), -limit, limit - 1);
    const int lastRow = clampInt((int)floorf((centerZ + range) / spacing), -limit, limit - 1);
    for (int col = firstCol; col <= lastCol; ++col)
        for (int row = firstRow; row <= lastRow; ++row)
            for (int slot = 0; slot < PicoGTALandscape::BLOCK_SLOTS; ++slot)
            {
                PicoGTABuildingSpecRAM spec;
                if (!landscape.mapBuilding(col, row, slot, spec))
                    continue;
                const float x = (spec.getX() - west) * step;
                const float z = (spec.getZ() - north) * step;
                const float hw = spec.getWidth() * step * 0.5f;
                const float hd = spec.getDepth() * step * 0.5f;
                const int x0 = clampInt((int)floorf(x - hw), 0, size);
                const int z0 = clampInt((int)floorf(z - hd), 0, size);
                const int x1 = clampInt((int)ceilf(x + hw), 0, size);
                const int z1 = clampInt((int)ceilf(z + hd), 0, size);
                drawFillRect(draw, left + x0, top + z0, x1 - x0, z1 - z0,
                             spec.getType() == 1 ? PicoGTALandscape::COLOR_ROOF : PicoGTALandscape::COLOR_GLASS);
            }
    const int px = (int)roundf((player->position.x - west) * step);
    const int pz = (int)roundf((player->position.y - north) * step);
    if (px >= 1 && px < size - 1 && pz >= 1 && pz < size - 1)
        drawFillRect(draw, left + px - 1, top + pz - 1, 3, 3, PicoGTALandscape::COLOR_PLAYER);
}

void PicoGTA::drawMinimap(Draw *canvas)
{
    if (!canvas || !player)
        return;
    const int size = scaleY(canvas, minimapSize);
    if (size <= 0)
        return;
    const int left = scaleX(canvas, 3.0f);
    const int top = scaleY(canvas, 3.0f);
    const float centerX = (float)player->position.x;
    const float centerZ = (float)player->position.y;
    const float step = size / (minimapRange * 2.0f);
    const float middleX = left + size * 0.5f;
    const float middleZ = top + size * 0.5f;
    const int thickness = maxFloat(1.0f, (float)scaleY(canvas, 2.0f));
    drawFillRect(canvas, left, top, size, size, PicoGTALandscape::COLOR_BLACK);

    drawMapRoads(canvas, left, top, size, centerX, centerZ, minimapRange, thickness);

    for (int i = 0; i < landscape.getBuildingCount(); ++i)
    {
        const PicoGTABuilding *building = landscape.getBuilding(i);
        if (!building)
            continue;
        float startX = middleX + (building->x - centerX - building->halfWidth) * step;
        float endX = middleX + (building->x - centerX + building->halfWidth) * step;
        float startZ = middleZ + (building->z - centerZ - building->halfDepth) * step;
        float endZ = middleZ + (building->z - centerZ + building->halfDepth) * step;
        startX = maxFloat(startX, (float)left);
        startZ = maxFloat(startZ, (float)top);
        endX = minFloat(endX, (float)(left + size));
        endZ = minFloat(endZ, (float)(top + size));
        if (endX - startX < 1.0f || endZ - startZ < 1.0f)
            continue;
        drawFillRect(canvas, (int)startX, (int)startZ,
                     (int)(endX - startX), (int)(endZ - startZ),
                     PicoGTALandscape::COLOR_SIDEWALK);
    }

    drawOutlineRect(canvas, left, top, size, size, PicoGTALandscape::COLOR_HORIZON);
    const int dot = maxFloat((float)scaleY(canvas, 3.0f), 2.0f);
    const int tip = dot + scaleY(canvas, 3.0f);
    drawFillRect(canvas,
                 (int)(middleX + cosf(heading) * tip - 1.0f),
                 (int)(middleZ + sinf(heading) * tip - 1.0f),
                 2, 2, PicoGTALandscape::COLOR_LINE);
    drawFillRect(canvas, (int)(middleX - dot / 2.0f),
                 (int)(middleZ - dot / 2.0f), dot, dot, PicoGTALandscape::COLOR_PLAYER);

    const int remoteDot = maxFloat((float)scaleY(canvas, 2.0f), 2.0f);
    for (int i = 0; i < MAX_REMOTE_PLAYERS; ++i)
    {
        const RemotePlayer &remote = remotePlayers[i];
        if (!remote.active || !remote.player)
            continue;
        const float remoteX = middleX + (remote.player->position.x - centerX) * step;
        const float remoteZ = middleZ + (remote.player->position.y - centerZ) * step;
        if (remoteX >= left && remoteX < left + size &&
            remoteZ >= top && remoteZ < top + size)
        {
            drawFillRect(canvas, (int)(remoteX - remoteDot / 2.0f),
                         (int)(remoteZ - remoteDot / 2.0f),
                         remoteDot, remoteDot, remote.color);
        }
    }

    char coordinates[24];
    snprintf(coordinates, sizeof(coordinates), "%d,%d",
             (int)floorf(centerX / PicoGTALandscape::ROAD_SPACING),
             (int)floorf(centerZ / PicoGTALandscape::ROAD_SPACING));
    drawText(canvas, left, top + size + scaleY(canvas, 2.0f),
             coordinates, PicoGTALandscape::COLOR_LINE);
}

void PicoGTA::drawOptions(const char *const *options, int count, int selection,
                          int firstY, int lineHeight)
{
    if (!draw || !options || count <= 0)
        return;
    const int width = (int)draw->getDisplaySize().x;
    for (int index = 0; index < count; ++index)
    {
        if (!options[index])
            continue;
        const int rowY = firstY + index * lineHeight;
        if (index == selection)
        {
            drawFillRect(draw, 0, rowY, width, lineHeight, 0x0000);
            drawText(draw, width * 4 / 128, rowY, options[index], 0xFFFF);
        }
        else
        {
            drawText(draw, width * 4 / 128, rowY, options[index], 0x0000);
        }
    }
}

void PicoGTA::drawFullScreenMenu()
{
    if (!draw)
        return;
    const Vector screen = draw->getDisplaySize();
    const int width = (int)screen.x;
    const int height = (int)screen.y;
    const int lineHeight = fontHeight() + 1;
    const int footerY = height - (int)maxFloat(lineHeight + scaleY(draw, 2.0f), scaleY(draw, 18.0f));
    if (multiplayerView == VIEW_MAP)
    {
        if (mapDirty)
        {
            draw->fillScreen(0xFFFF);
            const int size = minFloat(width, footerY);
            const float range = mapZoom == 0   ? PicoGTALandscape::ROAD_SPACING * 0.5f
                                : mapZoom == 2 ? PicoGTALandscape::ROAD_SPACING * 2.0f
                                               : PicoGTALandscape::ROAD_SPACING;
            drawCityMap((width - size) / 2, 0, size, mapX, mapZ, range);
            drawText(draw, 2, footerY, "Arrows: pan  BACK", 0x0000);
            draw->swap();
            mapDirty = false;
        }
        return;
    }
    draw->fillScreen(0xFFFF);

    // rain droplet effect
    for (int i = 0; i < 8; ++i)
    {
        const uint32_t seed = (frameClock + i * 37) & 0xFF;
        const int x = (int)((frameClock + seed * 13) % width);
        const int y = (int)((frameClock * 2 + seed * 7 + i * 23) % height);
        drawFillRect(draw, x, y, 1, 1, 0x0000);
        drawFillRect(draw, x - 1, y, 1, 1, 0x0000);
        drawFillRect(draw, x + 1, y, 1, 1, 0x0000);
        drawFillRect(draw, x, y - 1, 1, 1, 0x0000);
        drawFillRect(draw, x, y + 1, 1, 1, 0x0000);
    }

    // section menu skips title
    if (!(multiplayerView == VIEW_MENU && !multiplayerMenuOriginTitle))
    {
        const char *title = "MULTIPLAYER";
        if (multiplayerView == VIEW_TITLE)
            title = "PicoGTA";
        else if (multiplayerView == VIEW_LOBBIES)
            title = "OPEN LOBBIES";
        else if (multiplayerView == VIEW_ERROR)
            title = "MULTIPLAYER ERROR";
        drawCenteredText(draw, scaleY(draw, 6.0f), title, 0x0000);
    }

    const char *footer = "";
    if (multiplayerView == VIEW_TITLE)
    {
        const int boxWidth = width * 56 / 128;
        const int boxHeight = height / 4;
        const char *options[] = {"Play solo", "Multiplayer"};
        for (int i = 0; i < 2; ++i)
        {
            const int boxY = height / 4 + i * boxHeight;
            const bool selected = multiplayerSelection == i;
            drawFillRect(draw, width * 36 / 128, boxY, boxWidth, boxHeight,
                         selected ? 0x0000 : 0xFFFF);
            const int textX = width / 2 - textWidth(draw, options[i]) / 2;
            drawText(draw, textX, boxY + boxHeight / 2 - fontHeight() / 2,
                     options[i], selected ? 0xFFFF : 0x0000);
        }
    }
    else if (multiplayerView == VIEW_MENU && multiplayerMenuOriginTitle)
    {
        if (multiplayerLobbyId[0])
        {
            char peers[32];
            snprintf(peers, sizeof(peers), "Online: %d peers", remotePlayerCount);
            drawCenteredText(draw, height / 3, peers, 0x0000);
            const char *options[] = {"Leave lobby", "Leave game"};
            drawOptions(options, 2, multiplayerSelection, height / 2, lineHeight);
        }
        else
        {
            const char *options[] = {"Create lobby (4)", "Join lobby", "Back"};
            drawOptions(options, 3, multiplayerSelection,
                        height / 2 - (3 * lineHeight) / 2, lineHeight);
        }
    }
    else if (multiplayerView == VIEW_MENU)
    {
        // Ghouls-style sectioned menu
        const int boxX = width * 76 / 128;
        const int contentWidth = boxX;

        if (multiplayerSelection == 0)
        {
            const int size = minFloat(contentWidth - 4, footerY - 4);
            const int top = (footerY - size) / 2;
            drawCityMap(2, top, size, player->position.x, player->position.y, PicoGTALandscape::ROAD_SPACING);
            if (mapFocused)
                drawOutlineRect(draw, 1, top - 1, size + 2, size + 2, PicoGTALandscape::COLOR_PLAYER);
            footer = "CENTER: Open map";
        }
        else if (multiplayerSelection == 1)
        {
            if (multiplayerMenuSub >= 0)
            {
                const int subCount = multiplayerLobbyId[0] ? 1 : 2;
                const char *options[2];
                options[0] = multiplayerLobbyId[0] ? "Leave lobby" : "Create lobby (4)";
                if (!multiplayerLobbyId[0])
                    options[1] = "Join lobby";
                for (int i = 0; i < subCount; ++i)
                {
                    const int rowY = height / 3 + i * lineHeight;
                    if (i == multiplayerMenuSub)
                    {
                        drawFillRect(draw, 0, rowY, contentWidth, lineHeight, 0x0000);
                        drawText(draw, width * 4 / 128, rowY, options[i], 0xFFFF);
                    }
                    else
                        drawText(draw, width * 4 / 128, rowY, options[i], 0x0000);
                }
            }
            else if (multiplayerLobbyId[0])
            {
                char peers[32];
                snprintf(peers, sizeof(peers), "Online: %d peers", remotePlayerCount);
                drawText(draw, width * 4 / 128, height / 3, peers, 0x0000);
            }
            else
                drawText(draw, width * 4 / 128, height / 3, "Not in a lobby", 0x0000);
        }

        drawOutlineRect(draw, boxX, height * 6 / 64,
                        width * 46 / 128, height * 46 / 64, 0x0000);
        const char *sections[] = {"Map", "Multiplayer", "Leave Game"};
        for (int i = 0; i < 3; ++i)
        {
            const int rowY = height * (14 + i * 13) / 64;
            if (multiplayerSelection == i && !mapFocused)
            {
                drawFillRect(draw, boxX, rowY - scaleY(draw, 1.0f),
                             width * 46 / 128, lineHeight + scaleY(draw, 2.0f), 0x0000);
                drawText(draw, width * 80 / 128, rowY, sections[i], 0xFFFF);
            }
            else
                drawText(draw, width * 80 / 128, rowY, sections[i], 0x0000);
        }
    }
    else if (multiplayerView == VIEW_LOBBIES)
    {
        if (multiplayerLobbyCount > 0)
        {
            const int visibleCount = multiplayerLobbyCount < 4 ? multiplayerLobbyCount : 4;
            int start = multiplayerLobbyIndex - visibleCount + 1;
            const int maximumStart = multiplayerLobbyCount - visibleCount;
            if (start < 0)
                start = 0;
            if (start > maximumStart)
                start = maximumStart;
            const int count = multiplayerLobbyCount - start < visibleCount
                                  ? multiplayerLobbyCount - start
                                  : visibleCount;
            char labels[MAX_LOBBIES][32];
            const char *options[MAX_LOBBIES];
            for (int i = 0; i < count; ++i)
            {
                const Lobby &lobby = multiplayerLobbies[start + i];
                snprintf(labels[i], sizeof(labels[i]), "%.8s %d/%d",
                         lobby.id, lobby.playerCount, lobby.maxPlayers);
                options[i] = labels[i];
            }
            drawOptions(options, count, multiplayerLobbyIndex - start,
                        height / 3, lineHeight);
            if (start > 0)
                drawText(draw, width * 120 / 128, height * 20 / 64, "^", 0x0000);
            if (start + count < multiplayerLobbyCount)
                drawText(draw, width * 120 / 128, height * 55 / 64, "v", 0x0000);
        }
        else
        {
            drawCenteredText(draw, height / 2, "No open lobbies", 0x0000);
        }
    }
    else if (multiplayerView == VIEW_PENDING)
    {
        char line[23];
        copyText(line, sizeof(line), multiplayerStatus);
        if (strlen(line) > 22)
            line[22] = '\0';
        drawCenteredText(draw, height / 2, line, 0x0000);
        footer = "";
    }
    else
    {
        const size_t statusLength = strlen(multiplayerStatus);
        char line[23];
        size_t offset = 0;
        int y = height / 2 - lineHeight;
        do
        {
            size_t count = statusLength - offset;
            if (count > 22)
                count = 22;
            memcpy(line, multiplayerStatus + offset, count);
            line[count] = '\0';
            drawCenteredText(draw, y, line, 0x0000);
            offset += count;
            y += lineHeight;
        } while (offset < statusLength && y < footerY);
        footer = "CENTER/BACK MENU";
    }

    if (footer && footer[0])
        drawText(draw, width * 4 / 128, footerY, footer, 0x0000);
    draw->swap();
}

void PicoGTA::handleMenuInput()
{
    if (!inputPressed)
        return;
    const int key = lastInput;
    if (multiplayerView == VIEW_TITLE)
    {
        if (key == INPUT_KEY_BACK)
        {
            multiplayerExitReady = true;
        }
        else if (key == INPUT_KEY_UP || key == INPUT_KEY_DOWN)
        {
            multiplayerSelection = 1 - multiplayerSelection;
        }
        else if (key == INPUT_KEY_CENTER)
        {
            multiplayerMenuOriginTitle = true;
            if (!startGame())
                setMultiplayerError("Unable to start Pico City");
            else if (multiplayerSelection == 0)
            {
                multiplayerView = VIEW_GAME;
                multiplayerMenuOriginTitle = false;
            }
            else
            {
                multiplayerView = VIEW_MENU;
                multiplayerSelection = 0;
            }
        }
        return;
    }

    if (multiplayerView == VIEW_PENDING)
    {
        if (key == INPUT_KEY_BACK)
            leaveMultiplayer(false, "Connection cancelled");
        return;
    }

    if (multiplayerView == VIEW_ERROR)
    {
        if (key == INPUT_KEY_BACK || key == INPUT_KEY_CENTER)
        {
            multiplayerView = VIEW_MENU;
            multiplayerSelection = 0;
            multiplayerMenuSub = -1;
        }
        return;
    }

    if (multiplayerView == VIEW_LOBBIES)
    {
        if (key == INPUT_KEY_BACK)
        {
            multiplayerView = VIEW_MENU;
            multiplayerSelection = 1;
        }
        else if ((key == INPUT_KEY_UP || key == INPUT_KEY_DOWN) &&
                 multiplayerLobbyCount > 0)
        {
            if (key == INPUT_KEY_UP)
                multiplayerLobbyIndex =
                    (multiplayerLobbyIndex + multiplayerLobbyCount - 1) % multiplayerLobbyCount;
            else
                multiplayerLobbyIndex = (multiplayerLobbyIndex + 1) % multiplayerLobbyCount;
        }
        else if (key == INPUT_KEY_CENTER && multiplayerLobbyCount > 0)
        {
            joinMultiplayerLobby(multiplayerLobbies[multiplayerLobbyIndex].id);
        }
        return;
    }

    if (multiplayerView == VIEW_MAP)
    {
        const float stride = PicoGTALandscape::ROAD_SPACING / 4;
        const float bound = PicoGTALandscape::WORLD_HALF - PicoGTALandscape::ROAD_SPACING;
        if (key == INPUT_KEY_BACK)
            multiplayerView = VIEW_MENU;
        else if (key == INPUT_KEY_LEFT || key == INPUT_KEY_RIGHT)
            mapX = clampFloat(mapX + (key == INPUT_KEY_LEFT ? -stride : stride), -bound, bound);
        else if (key == INPUT_KEY_UP || key == INPUT_KEY_DOWN)
            mapZ = clampFloat(mapZ + (key == INPUT_KEY_UP ? -stride : stride), -bound, bound);
        else if (key == INPUT_KEY_CENTER)
            mapZoom = (mapZoom + 1) % 3;
        mapDirty = true;
        return;
    }

    if (multiplayerView != VIEW_MENU)
        return;

    if (!multiplayerMenuOriginTitle)
    {
        // Play menu-click sound.
        Game *game = getGame();
        if (game && game->getSound())
            game->getSound()->playWAV(ASSETS_FOLDER "menu-click.wav");
        // section menu navigation
        if (key == INPUT_KEY_BACK)
        {
            if (multiplayerMenuSub >= 0)
                multiplayerMenuSub = -1;
            else
                multiplayerView = VIEW_GAME;
            return;
        }
        if (multiplayerMenuSub >= 0)
        {
            const int subCount = multiplayerLobbyId[0] ? 1 : 2;
            if (key == INPUT_KEY_UP || key == INPUT_KEY_DOWN)
                multiplayerMenuSub = (multiplayerMenuSub + 1) % subCount;
            else if (key == INPUT_KEY_CENTER)
            {
                if (multiplayerLobbyId[0])
                    leaveMultiplayer(false);
                else if (multiplayerMenuSub == 0)
                    createMultiplayerLobby();
                else
                    fetchMultiplayerLobbies();
            }
            return;
        }
        if (key == INPUT_KEY_LEFT)
        {
            multiplayerSelection = 0;
            mapFocused = true;
        }
        else if (key == INPUT_KEY_RIGHT)
            mapFocused = false;
        else if (key == INPUT_KEY_UP || key == INPUT_KEY_DOWN)
        {
            mapFocused = false;
            multiplayerSelection =
                (multiplayerSelection + (key == INPUT_KEY_UP ? 2 : 1)) % 3;
        }
        else if (key == INPUT_KEY_CENTER)
        {
            if (multiplayerSelection == 0)
            {
                const float bound = PicoGTALandscape::WORLD_HALF - PicoGTALandscape::ROAD_SPACING;
                mapX = clampFloat(player->position.x, -bound, bound);
                mapZ = clampFloat(player->position.y, -bound, bound);
                mapDirty = true;
                multiplayerView = VIEW_MAP;
            }
            else if (multiplayerSelection == 1)
                multiplayerMenuSub = 0;
            else if (multiplayerSelection == 2)
                endGame();
        }
        return;
    }

    if (key == INPUT_KEY_BACK)
    {
        if (multiplayerMenuOriginTitle)
        {
            multiplayerView = VIEW_TITLE;
            multiplayerSelection = 1;
            multiplayerMenuOriginTitle = false;
        }
        else
        {
            multiplayerView = VIEW_GAME;
        }
        return;
    }

    if (key == INPUT_KEY_UP || key == INPUT_KEY_DOWN)
    {
        const int optionCount = multiplayerLobbyId[0] ? 2 : 3;
        if (key == INPUT_KEY_UP)
            multiplayerSelection = (multiplayerSelection + optionCount - 1) % optionCount;
        else
            multiplayerSelection = (multiplayerSelection + 1) % optionCount;
        return;
    }

    if (key != INPUT_KEY_CENTER)
        return;
    if (multiplayerLobbyId[0])
    {
        if (multiplayerSelection == 0)
            leaveMultiplayer(false);
        else
            leaveMultiplayer(true);
    }
    else if (multiplayerSelection == 0)
    {
        createMultiplayerLobby();
    }
    else if (multiplayerSelection == 1)
    {
        fetchMultiplayerLobbies();
    }
    else if (multiplayerMenuOriginTitle)
    {
        multiplayerView = VIEW_TITLE;
        multiplayerSelection = 1;
        multiplayerMenuOriginTitle = false;
    }
    else
    {
        endGame();
    }
}

void PicoGTA::setMultiplayerError(const char *text)
{
    copyText(multiplayerStatus, sizeof(multiplayerStatus),
             text && text[0] ? text : "Multiplayer request failed");
    multiplayerView = VIEW_ERROR;
    if (!multiplayerLobbyId[0])
        multiplayerConnectionState = CONNECTION_IDLE;
    ENGINE_LOG_INFO("[PicoGTA:multiplayer] %s\n", multiplayerStatus);
}

bool PicoGTA::ensureMultiplayerPlayerId()
{
    if (multiplayerPlayerId[0])
        return true;

    const uint32_t ticks = (uint32_t)TIME_MILLIS;
    const uint32_t counter = ++multiplayerIdCounter;
    const uint32_t nonce = cityMap.nextRandom(0x7FFFFFFFu) ^ ticks ^
                           (counter * 0x9E3779B9u) ^
                           (uint32_t)(uintptr_t)this;
    const int length = snprintf(multiplayerPlayerId, sizeof(multiplayerPlayerId),
                                "pico-%08lx-%08lx-%08lx",
                                (unsigned long)ticks, (unsigned long)nonce,
                                (unsigned long)counter);
    if (length <= 0 || (size_t)length >= sizeof(multiplayerPlayerId))
    {
        multiplayerPlayerId[0] = '\0';
        setMultiplayerError("Could not create a multiplayer player ID");
        return false;
    }
    return true;
}

bool PicoGTA::beginMultiplayerRequest(HttpAction action, const char *payload)
{
    if (httpRequestActive || !HTTP_REQUEST_IS_FINISHED())
    {
        if (action == REQUEST_REMOVE)
            finishMultiplayerLeave("Another HTTP request is still in progress");
        else
            setMultiplayerError("A request is already in progress");
        return false;
    }

    char url[256];
    char requestPayload[256];
    requestPayload[0] = '\0';
    const char *method = "POST";
    const char *status = nullptr;
    const char *path = nullptr;
    if (action == REQUEST_LIST)
    {
        const int length = snprintf(url, sizeof(url), "%slobbies/%d/%d/",
                                    multiplayerApi, 4, MAX_LOBBIES);
        if (length <= 0 || (size_t)length >= sizeof(url))
        {
            setMultiplayerError("Lobby URL is too long");
            return false;
        }
        method = "GET";
        status = "Fetching lobbies...";
    }
    else if (action == REQUEST_CREATE)
    {
        path = "lobby/create/";
        status = "Creating lobby...";
        const int length = snprintf(requestPayload, sizeof(requestPayload),
                                    "{\"max_players\":4,\"data\":{}}");
        if (length <= 0 || (size_t)length >= sizeof(requestPayload))
        {
            setMultiplayerError("Could not prepare the create request");
            return false;
        }
    }
    else if (action == REQUEST_JOIN)
    {
        path = "lobby/join/";
        status = "Joining lobby...";
    }
    else if (action == REQUEST_REMOVE)
    {
        path = "lobby/remove/";
        status = "Leaving lobby...";
    }
    else
    {
        setMultiplayerError("Unsupported multiplayer request");
        return false;
    }

    if (path)
    {
        const int length = snprintf(url, sizeof(url), "%s%s", multiplayerApi, path);
        if (length <= 0 || (size_t)length >= sizeof(url))
        {
            if (action == REQUEST_REMOVE)
                finishMultiplayerLeave("Lobby URL is too long");
            else
                setMultiplayerError("Lobby URL is too long");
            return false;
        }
        if (!multiplayerPlayerId[0] ||
            (action == REQUEST_JOIN && !multiplayerTargetLobbyId[0]) ||
            (action == REQUEST_REMOVE && !multiplayerLobbyId[0]))
        {
            if (action == REQUEST_REMOVE)
                finishMultiplayerLeave("Missing lobby or player ID");
            else
                setMultiplayerError("Missing lobby or player ID");
            return false;
        }
        if (action == REQUEST_JOIN || action == REQUEST_REMOVE)
        {
            size_t position = 0;
            const char lobbyPrefix[] = "{\"lobby_id\":";
            memcpy(requestPayload, lobbyPrefix, sizeof(lobbyPrefix) - 1);
            position = sizeof(lobbyPrefix) - 1;
            requestPayload[position] = '\0';
            const char *lobbyId = action == REQUEST_REMOVE
                                      ? multiplayerLobbyId
                                      : multiplayerTargetLobbyId;
            if (!lobbyId[0] ||
                !appendJsonQuoted(requestPayload, sizeof(requestPayload), position, lobbyId))
            {
                if (action == REQUEST_REMOVE)
                    finishMultiplayerLeave("Could not encode the lobby ID");
                else
                    setMultiplayerError("Could not encode the lobby ID");
                return false;
            }
            const char playerPrefix[] = ",\"player_id\":";
            if (position + sizeof(playerPrefix) >= sizeof(requestPayload))
            {
                if (action == REQUEST_REMOVE)
                    finishMultiplayerLeave("Multiplayer request is too large");
                else
                    setMultiplayerError("Multiplayer request is too large");
                return false;
            }
            memcpy(requestPayload + position, playerPrefix, sizeof(playerPrefix) - 1);
            position += sizeof(playerPrefix) - 1;
            requestPayload[position] = '\0';
            if (!appendJsonQuoted(requestPayload, sizeof(requestPayload), position,
                                  multiplayerPlayerId) ||
                position + 2 > sizeof(requestPayload))
            {
                if (action == REQUEST_REMOVE)
                    finishMultiplayerLeave("Could not encode the player ID");
                else
                    setMultiplayerError("Could not encode the player ID");
                return false;
            }
            requestPayload[position++] = '}';
            requestPayload[position] = '\0';
        }
    }

    if (!HTTP_SEND_REQUEST(url, method, multiplayerHeaders, requestPayload))
    {
        if (action == REQUEST_REMOVE)
            finishMultiplayerLeave("Could not start the HTTP request");
        else
        {
            if (action == REQUEST_JOIN)
                multiplayerTargetLobbyId[0] = '\0';
            setMultiplayerError("Could not start the HTTP request");
        }
        return false;
    }

    httpRequestActive = true;
    httpAction = action;
    copyText(multiplayerStatus, sizeof(multiplayerStatus), status);
    multiplayerView = VIEW_PENDING;
    return true;
}

void PicoGTA::fetchMultiplayerLobbies()
{
    multiplayerLobbyCount = 0;
    multiplayerLobbyIndex = 0;
    for (int i = 0; i < MAX_LOBBIES; ++i)
    {
        multiplayerLobbies[i].id[0] = '\0';
        multiplayerLobbies[i].playerCount = 0;
        multiplayerLobbies[i].maxPlayers = 0;
    }
    beginMultiplayerRequest(REQUEST_LIST);
}

void PicoGTA::createMultiplayerLobby()
{
    if (!ensureMultiplayerPlayerId())
        return;
    multiplayerTargetLobbyId[0] = '\0';
    beginMultiplayerRequest(REQUEST_CREATE);
}

void PicoGTA::joinMultiplayerLobby(const char *lobbyId)
{
    if (!ensureMultiplayerPlayerId())
        return;
    if (!lobbyId || !lobbyId[0] ||
        !copyText(multiplayerTargetLobbyId, sizeof(multiplayerTargetLobbyId), lobbyId))
    {
        multiplayerTargetLobbyId[0] = '\0';
        setMultiplayerError("Invalid lobby ID");
        return;
    }
    beginMultiplayerRequest(REQUEST_JOIN);
}

void PicoGTA::pollMultiplayerHttp()
{
    if (!httpRequestActive || !HTTP_REQUEST_IS_FINISHED())
        return;

    const HttpAction action = httpAction;
    char response[HTTP_RESPONSE_SIZE];
    response[0] = '\0';
    const bool hasResponse = HTTP_GET_RESPONSE(response, sizeof(response));
    httpRequestActive = false;
    httpAction = REQUEST_NONE;

    char serverError[96];
    serverError[0] = '\0';
    getServerError(response, serverError, sizeof(serverError));
    if (hasResponse)
        ENGINE_LOG_INFO("Server response: %.200s\n", response);

    if (action == REQUEST_REMOVE)
    {
        if (serverError[0])
        {
            if (strcmp(serverError, "Lobby not found") == 0)
            {
                // Lobby already gone
                serverError[0] = '\0';
            }
            else
            {
                finishMultiplayerLeave(serverError);
                return;
            }
        }
        if (!hasResponse || !response[0])
        {
            finishMultiplayerLeave(
                "Could not confirm lobby removal; this backend does not expose HTTP status");
            return;
        }
        if (!hasJsonObjectShape(response))
        {
            finishMultiplayerLeave("Invalid lobby removal response");
            return;
        }
        finishMultiplayerLeave();
        return;
    }

    if (!hasResponse || !response[0])
    {
        if (action == REQUEST_JOIN)
            multiplayerTargetLobbyId[0] = '\0';
        setMultiplayerError("No HTTP response body");
        return;
    }

    if (serverError[0])
    {
        if (action == REQUEST_JOIN)
            multiplayerTargetLobbyId[0] = '\0';
        setMultiplayerError(serverError);
        return;
    }

    if (action == REQUEST_LIST)
    {
        char arrayText[HTTP_RESPONSE_SIZE];
        if (!getJsonString("lobbies", response, arrayText, sizeof(arrayText)) ||
            arrayText[0] != '[')
        {
            setMultiplayerError("Invalid lobby list response");
            return;
        }

        for (int i = 0; i < MAX_LOBBIES; ++i)
        {
            char *lobbyJson = JSON_GET_ARRAY_VALUE("lobbies", (uint32_t)i, response);
            if (!lobbyJson)
                break;
            char lobbyId[MAX_LOBBY_ID_LENGTH + 1];
            int playerCount = 0;
            int maxPlayers = 0;
            const bool valid =
                getJsonString("lobby_id", lobbyJson, lobbyId, sizeof(lobbyId)) &&
                lobbyId[0] &&
                getJsonInt("player_count", lobbyJson, playerCount) &&
                getJsonInt("max_players", lobbyJson, maxPlayers) &&
                playerCount >= 0 && maxPlayers > playerCount && maxPlayers > 0;
            ENGINE_MEM_FREE(lobbyJson);
            if (!valid)
                continue;
            Lobby &lobby = multiplayerLobbies[multiplayerLobbyCount++];
            copyText(lobby.id, sizeof(lobby.id), lobbyId);
            lobby.playerCount = playerCount;
            lobby.maxPlayers = maxPlayers;
        }
        multiplayerLobbyIndex = 0;
        multiplayerStatus[0] = '\0';
        multiplayerView = VIEW_LOBBIES;
        return;
    }

    if (action == REQUEST_CREATE)
    {
        char lobbyId[MAX_LOBBY_ID_LENGTH + 1];
        if (!getJsonString("lobby_id", response, lobbyId, sizeof(lobbyId)) ||
            !lobbyId[0])
        {
            setMultiplayerError("Server returned no lobby ID");
            return;
        }
        copyText(multiplayerTargetLobbyId, sizeof(multiplayerTargetLobbyId), lobbyId);
        joinMultiplayerLobby(lobbyId);
        return;
    }

    if (action == REQUEST_JOIN)
    {
        if (!hasJsonObjectShape(response) || !multiplayerTargetLobbyId[0])
        {
            multiplayerTargetLobbyId[0] = '\0';
            setMultiplayerError("Invalid lobby join response");
            return;
        }
        copyText(multiplayerLobbyId, sizeof(multiplayerLobbyId),
                 multiplayerTargetLobbyId);
        multiplayerTargetLobbyId[0] = '\0';
        connectMultiplayer();
        return;
    }

    setMultiplayerError("Unexpected multiplayer response");
}

void PicoGTA::connectMultiplayer()
{
    if (!multiplayerLobbyId[0])
    {
        setMultiplayerError("Missing lobby ID");
        return;
    }
    char url[256];
    const int length = snprintf(url, sizeof(url), "%s%s/",
                                multiplayerWebSocket, multiplayerLobbyId);
    if (length <= 0 || (size_t)length >= sizeof(url))
    {
        leaveMultiplayer(false, "WebSocket URL is too long");
        return;
    }

    multiplayerConnectionState = CONNECTION_IDLE;
    copyText(multiplayerStatus, sizeof(multiplayerStatus), "Connecting...");
    multiplayerView = VIEW_PENDING;
    multiplayerConnectStartMillis = (uint32_t)TIME_MILLIS;
    if (!HTTP_WEBSOCKET_START(url, PICO_GTA_WS_PORT))
    {
        leaveMultiplayer(false, "Connection failed: WebSocket could not start");
        return;
    }

    multiplayerConnectionState = CONNECTION_CONNECTING;
}

void PicoGTA::pollMultiplayerWebSocket()
{
    if (multiplayerConnectionState != CONNECTION_ACTIVE)
        return;
    if (!HTTP_WEBSOCKET_IS_CONNECTED())
    {
        multiplayerConnectionState = CONNECTION_LOST;
        copyText(multiplayerStatus, sizeof(multiplayerStatus), "Connection lost");
        return;
    }

    char messageBuffer[161];
    for (int drained = 0; drained < MULTIPLAYER_MAX_MESSAGES_PER_FRAME; ++drained)
    {
        if (!HTTP_GET_WEBSOCKET_RESPONSE(messageBuffer, sizeof(messageBuffer)))
            break;
        if (strcmp(messageBuffer, "PONG") != 0)
            processMultiplayerMessage(messageBuffer);
    }
}

void PicoGTA::updateMultiplayer()
{
    if (multiplayerConnectionState == CONNECTION_CONNECTING)
    {
        if (HTTP_WEBSOCKET_IS_CONNECTED())
        {
            multiplayerConnectionState = CONNECTION_ACTIVE;
            copyText(multiplayerStatus, sizeof(multiplayerStatus), "Connected");
            multiplayerView = VIEW_MENU;
            multiplayerMenuOriginTitle = false;
            multiplayerSelection = 0;
            multiplayerLastSendFrame = frameClock;
        }
        else if ((uint32_t)TIME_MILLIS - multiplayerConnectStartMillis >
                 MULTIPLAYER_CONNECT_TIMEOUT_MS)
        {
            leaveMultiplayer(false, "Connection timed out");
        }
    }
    else if (multiplayerConnectionState == CONNECTION_ACTIVE)
    {
        for (int i = 0; i < MAX_REMOTE_PLAYERS; ++i)
        {
            RemotePlayer &remote = remotePlayers[i];
            if (remote.active &&
                frameClock - remote.lastSeenFrame > MULTIPLAYER_REMOTE_TIMEOUT_FRAMES)
                removeRemotePlayer(remote.id);
        }

        if (!HTTP_WEBSOCKET_IS_CONNECTED())
        {
            multiplayerConnectionState = CONNECTION_LOST;
            copyText(multiplayerStatus, sizeof(multiplayerStatus), "Connection lost");
        }
        else if (frameClock - multiplayerLastSendFrame >=
                 MULTIPLAYER_SEND_INTERVAL_FRAMES)
        {
            multiplayerLastSendFrame = frameClock;
            char packet[161];
            const float wireHeading = atan2f(sinf(heading), cosf(heading));
            if (!player ||
                !packMultiplayerMessage(multiplayerPlayerId, "state",
                                        player ? player->position.x : 0.0f,
                                        player ? player->position.y : 0.0f,
                                        wireHeading, inCar, packet, sizeof(packet)) ||
                !HTTP_WEBSOCKET_SEND(packet))
            {
                multiplayerConnectionState = CONNECTION_LOST;
                copyText(multiplayerStatus, sizeof(multiplayerStatus),
                         "WebSocket send failed");
            }
        }
    }

    if (multiplayerConnectionState == CONNECTION_LOST)
    {
        char reason[96];
        copyText(reason, sizeof(reason),
                 multiplayerStatus[0] ? multiplayerStatus : "Connection lost");
        leaveMultiplayer(false, reason);
    }
}

void PicoGTA::processMultiplayerMessage(const char *messageText)
{
    ParsedMultiplayerMessage parsed;
    if (!parseMultiplayerMessage(messageText, parsed))
    {
        ENGINE_LOG_INFO("[PicoGTA:multiplayer] Ignored invalid WebSocket packet\n");
        return;
    }
    if (strcmp(parsed.playerId, multiplayerPlayerId) == 0)
        return;
    if (parsed.leave)
    {
        removeRemotePlayer(parsed.playerId);
        return;
    }
    if (parsed.x < -PicoGTALandscape::WORLD_HALF || parsed.x > PicoGTALandscape::WORLD_HALF ||
        parsed.z < -PicoGTALandscape::WORLD_HALF || parsed.z > PicoGTALandscape::WORLD_HALF ||
        parsed.heading < -1000.0f || parsed.heading > 1000.0f)
        return;

    RemotePlayer *remote = nullptr;
    for (int i = 0; i < MAX_REMOTE_PLAYERS; ++i)
    {
        if (remotePlayers[i].active &&
            strcmp(remotePlayers[i].id, parsed.playerId) == 0)
        {
            remote = &remotePlayers[i];
            break;
        }
    }
    if (!remote)
    {
        remote = createRemotePlayer(parsed.playerId);
        if (!remote)
            return;
    }

    const float dx = cosf(parsed.heading);
    const float dz = sinf(parsed.heading);
    const float rotation = atan2f(dz, dx) - cityPi * 0.5f;
    remote->player->position.x = parsed.x;
    remote->player->position.y = parsed.z;
    landscape.applyRoadElevation(remote->player);
    remote->player->direction.x = dx;
    remote->player->direction.y = dz;
    remote->player->set3DSpriteRotation(rotation);
    remote->player->is_visible = !parsed.inCar;
    remote->car->position.x = parsed.x;
    remote->car->position.y = parsed.z;
    landscape.applyRoadElevation(remote->car);
    remote->car->direction.x = dx;
    remote->car->direction.y = dz;
    remote->car->setFacingDirection(dx, dz);
    remote->car->is_visible = parsed.inCar;
    remote->lastSeenFrame = frameClock;
}

void PicoGTA::leaveMultiplayer(bool exitAfter, const char *notice)
{
    multiplayerExitAfterLeave = exitAfter;
    copyText(multiplayerLeaveNotice, sizeof(multiplayerLeaveNotice), notice);
    multiplayerConnectionState = CONNECTION_LEAVING;
    if (!multiplayerLobbyId[0])
    {
        finishMultiplayerLeave();
        return;
    }

    if (HTTP_WEBSOCKET_IS_CONNECTED())
    {
        char packet[161];
        if (packMultiplayerMessage(multiplayerPlayerId, "leave", 0.0f, 0.0f,
                                   0.0f, false, packet, sizeof(packet)) &&
            !HTTP_WEBSOCKET_SEND(packet))
            ENGINE_LOG_INFO("[PicoGTA:multiplayer] Could not relay leave message\n");
    }
    HTTP_WEBSOCKET_STOP();

    beginMultiplayerRequest(REQUEST_REMOVE);
}

void PicoGTA::finishMultiplayerLeave(const char *error)
{
    const bool exitAfter = multiplayerExitAfterLeave;
    char notice[sizeof(multiplayerLeaveNotice)];
    copyText(notice, sizeof(notice), multiplayerLeaveNotice);
    multiplayerExitAfterLeave = false;
    multiplayerLeaveNotice[0] = '\0';
    multiplayerConnectionState = error ? CONNECTION_ERROR : CONNECTION_IDLE;
    if (!error)
        multiplayerLobbyId[0] = '\0';
    multiplayerTargetLobbyId[0] = '\0';
    HTTP_WEBSOCKET_STOP();
    removeAllRemotePlayers();

    if (error)
    {
        if (notice[0])
            snprintf(multiplayerStatus, sizeof(multiplayerStatus), "%.81s; leave failed", notice);
        else
            snprintf(multiplayerStatus, sizeof(multiplayerStatus), "Leave failed: %s", error);
        multiplayerView = VIEW_ERROR;
        ENGINE_LOG_INFO("[PicoGTA:multiplayer] Leave failed: %s\n", error);
    }
    else if (notice[0])
    {
        copyText(multiplayerStatus, sizeof(multiplayerStatus), notice);
        multiplayerView = VIEW_ERROR;
        ENGINE_LOG_INFO("[PicoGTA:multiplayer] %s\n", notice);
    }
    else
    {
        copyText(multiplayerStatus, sizeof(multiplayerStatus), "Left lobby");
        multiplayerView = VIEW_MENU;
    }

    if (exitAfter)
    {
        multiplayerView = VIEW_GAME;
        multiplayerExitReady = true;
    }
}

PicoGTA::RemotePlayer *PicoGTA::createRemotePlayer(const char *playerId)
{
    if (!playerId || !playerId[0] ||
        remotePlayerCount >= MAX_REMOTE_PLAYERS)
        return nullptr;
    Game *game = getGame();
    Level *level = game
                       ? (game->current_level ? game->current_level : game->levels[0])
                       : nullptr;
    if (!level)
        return nullptr;

    int slot = -1;
    for (int i = 0; i < MAX_REMOTE_PLAYERS; ++i)
    {
        if (!remotePlayers[i].active)
        {
            slot = i;
            break;
        }
    }
    if (slot < 0)
        return nullptr;

    const uint16_t color = carColors[(slot + 1) % 6];
    Entity *remote = ENGINE_MEM_NEW Entity(
        remotePlayerNames[slot], ENTITY_3D_SPRITE, Vector(0.0f, 0.0f),
        Vector(0.6f, 1.5f), nullptr, nullptr, nullptr,
        CallbackEntityGame(), CallbackEntityGame(), CallbackEntityGame(),
        CallbackEntityDrawGame(), CallbackEntityEntityGame(), false,
        SPRITE_3D_HUMANOID, color);
    if (!remote || !remote->has3DSprite())
    {
        ENGINE_MEM_DELETE remote;
        return nullptr;
    }
    if (!addEntityToLevel(level, remote))
        return nullptr;

    PicoGTAVehicle *car = ENGINE_MEM_NEW PicoGTAVehicle(
        this, remoteCarNames[slot], Vector(0.0f, 0.0f),
        color, PICO_GTA_VEHICLE_REMOTE_CAR,
        static_cast<PicoGTAVehicleModel>((slot + 1) % PICO_GTA_VEHICLE_MODEL_COUNT),
        (slot + 1) % PICO_GTA_VEHICLE_TEXTURE_VARIANT_COUNT);
    if (!car || !car->sprite_3d)
    {
        ENGINE_MEM_DELETE car;
        level->entity_remove(remote);
        return nullptr;
    }
    car->is_visible = false;
    if (!addEntityToLevel(level, car))
    {
        level->entity_remove(remote);
        return nullptr;
    }

    RemotePlayer &entry = remotePlayers[slot];
    entry.active = true;
    if (!copyText(entry.id, sizeof(entry.id), playerId))
    {
        entry.active = false;
        level->entity_remove(car);
        level->entity_remove(remote);
        return nullptr;
    }
    entry.player = remote;
    entry.car = car;
    entry.color = color;
    entry.lastSeenFrame = frameClock;
    ++remotePlayerCount;
    return &entry;
}

void PicoGTA::removeRemotePlayer(const char *playerId)
{
    if (!playerId || !playerId[0])
        return;
    for (int i = 0; i < MAX_REMOTE_PLAYERS; ++i)
    {
        RemotePlayer &remote = remotePlayers[i];
        if (!remote.active || strcmp(remote.id, playerId) != 0)
            continue;

        Game *game = getGame();
        Level *level = game
                           ? (game->current_level ? game->current_level : game->levels[0])
                           : nullptr;
        if (level)
        {
            if (remote.car)
                level->entity_remove(remote.car);
            if (remote.player)
                level->entity_remove(remote.player);
        }
        remote.active = false;
        remote.id[0] = '\0';
        remote.player = nullptr;
        remote.car = nullptr;
        remote.color = 0;
        remote.lastSeenFrame = 0;
        if (remotePlayerCount > 0)
            --remotePlayerCount;
        return;
    }
}

void PicoGTA::removeAllRemotePlayers()
{
    for (int i = 0; i < MAX_REMOTE_PLAYERS; ++i)
    {
        if (remotePlayers[i].active)
            removeRemotePlayer(remotePlayers[i].id);
    }
    remotePlayerCount = 0;
}
