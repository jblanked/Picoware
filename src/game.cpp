#include "game.hpp"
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

    player = ENGINE_MEM_NEW Player(username, password);
    if (!player)
    {
        ENGINE_LOG_INFO("[PicoGTA:PicoGTA] Failed to create Player instance\n");
        return;
    }
    player->setCity(this);

    gameTime = ENGINE_MEM_NEW Time();
    if (!gameTime)
    {
        ENGINE_LOG_INFO("[PicoGTA:PicoGTA] Failed to create Time instance\n");
        ENGINE_MEM_DELETE player;
        player = nullptr;
    }
}

PicoGTA::~PicoGTA()
{
    shouldExit = true;
    HTTP_WEBSOCKET_STOP();
    stopGame();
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
                return BuildingModels::boundsMayBeVisible(
                    minimum, maximum, cullingCamera.position,
                    cullingCamera.direction, cullingCamera.height, screen,
                    false, light);
            };

            for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
            {
                Vehicle *car = traffic[i];
                if (!car)
                    continue;
                trafficVisibilityBeforeRender[i] = car->is_visible;
                if (car->is_visible &&
                    !boundsMayBeVisible(
                        car, Vehicle::VEHICLE_LENGTH * 0.5f, Vehicle::VEHICLE_HEIGHT))
                {
                    car->is_visible = false;
                }
            }
            for (int i = 0; i < PICO_GTA_PERSON_COUNT; ++i)
            {
                Pedestrian *person = people[i];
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
                entity->size.z > 0.0f ? entity->size.y : Vehicle::VEHICLE_HEIGHT;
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
        engine->render();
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
        Landscape::COLOR_LINE, Landscape::COLOR_SKY, camera);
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
        for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
            traffic[i] = nullptr;
        for (int i = 0; i < PICO_GTA_PERSON_COUNT; ++i)
            people[i] = nullptr;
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
        false, SPRITE_3D_NONE, Landscape::COLOR_BLACK);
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
    player->position.x = Landscape::SIDEWALK_OFFSET;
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

    RoadLocation parked;
    const bool haveParked = landscape.sampleRoad(0, 0, -7.5f, 7.5f, parked);
    const float parkedX = haveParked ? parked.x : Landscape::SIDEWALK_OFFSET;
    const float parkedZ = haveParked ? parked.z : 0.0f;
    playerCar = ENGINE_MEM_NEW Vehicle(
        this, "PlayerCar", Vector(parkedX, parkedZ),
        Landscape::COLOR_PLAYER, VEHICLE_PLAYER_CAR,
        VEHICLE_MODEL_SEDAN, 1);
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

    for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
    {
        traffic[i] = ENGINE_MEM_NEW Vehicle(
            this, trafficNames[i], Vector(0.0f, 0.0f),
            carColors[i % 6], VEHICLE_TRAFFIC,
            static_cast<VehicleModel>(i % VEHICLE_MODEL_COUNT),
            (i / VEHICLE_MODEL_COUNT) % VEHICLE_TEXTURE_VARIANT_COUNT);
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
        people[i] = ENGINE_MEM_NEW Pedestrian(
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
    if (engine)
    {
        landscape.release();
        engine->stop();
        ENGINE_MEM_DELETE engine;
        engine = nullptr;
    }
    landscape.release();
    playerCar = nullptr;
    for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
        traffic[i] = nullptr;
    for (int i = 0; i < PICO_GTA_PERSON_COUNT; ++i)
        people[i] = nullptr;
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
            const uint16_t half = TICKS_PER_DAY / 2;
            float lx, ly, lz;
            level->setShadowColor(0x39E7);
            if (gameTime->getTimeOfDay() == TIME_DAY)
            {
                // Sun arcs east -> west
                const float a = (1.0f - (float)t / (float)half * 2.0f) * (M_PI / 3.0f);
                lx = sinf(a);
                ly = cosf(a);
                lz = 0.0f;
            }
            else
            {
                // Night: dim, low moon
                const float a = ((float)(t - half) / (float)half * 2.0f - 1.0f) * (M_PI / 6.0f);
                lx = sinf(a) * 0.3f;
                ly = fabsf(cosf(a)) * 0.15f + 0.05f;
                lz = 0.0f;
                level->setShadowColor(0);
            }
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

    updateMultiplayer();

#ifdef PICO_GTA_DELAY_MS
    ENGINE_DELAY_MS(PICO_GTA_DELAY_MS);
#endif
}

void PicoGTA::backgroundRender(Entity *entity, Draw *canvas, Game *game, void *context)
{
    (void)entity;
    (void)game;
    PicoGTA *city = (PicoGTA *)context;
    if (city)
        city->drawBackground(canvas);
}

bool PicoGTA::carBlocked(float x, float z, int skipIndex,
                         int trafficAxis, int trafficLine,
                         int trafficDirection) const
{
    const bool candidateIsTraffic = skipIndex >= 0 && skipIndex < PICO_GTA_TRAFFIC_COUNT;
    const bool candidateIsCar = candidateIsTraffic || inCar;
    const float halfWidth = Vehicle::VEHICLE_WIDTH * 0.5f;
    const float halfLength = Vehicle::VEHICLE_LENGTH * 0.5f;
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

    for (int i = 0; i < PICO_GTA_TRAFFIC_COUNT; ++i)
    {
        Vehicle *car = traffic[i];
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

        if (absoluteFloat(x - car->position.x) < collisionX &&
            absoluteFloat(z - car->position.y) < collisionZ)
            return true;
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
            return true;
    }

    for (int i = 0; i < PICO_GTA_PERSON_COUNT; ++i)
    {
        Pedestrian *person = people[i];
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
            return true;
    }
    return false;
}

float PicoGTA::trafficLaneOffset(int axis, int direction) const
{
    // Axis 0 follows +Z and axis 1 follows +X; offset toward each direction's right.
    const float axisSide = axis == 0 ? -1.0f : 1.0f;
    const float directionSide = direction > 0 ? 1.0f : -1.0f;
    return axisSide * directionSide * trafficOffset;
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

    const float halfWidth = Vehicle::VEHICLE_WIDTH * 0.5f;
    const float halfLength = Vehicle::VEHICLE_LENGTH * 0.5f;

    for (int i = 0; i < PICO_GTA_PERSON_COUNT; ++i)
    {
        Pedestrian *person = people[i];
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
        Vehicle *car = traffic[i];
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
        Vehicle *car = remotePlayers[i].car;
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

void PicoGTA::spawnTraffic(int index)
{
    if (index < 0 || index >= PICO_GTA_TRAFFIC_COUNT || !traffic[index] || !player)
        return;

    const float edge = Landscape::WORLD_HALF - 4.0f;
    const float spacing = Landscape::ROAD_SPACING;
    int axis = 0;
    int line = 0;
    int direction = 1;
    float along = 0.0f;
    RoadLocation location;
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
    if (targetAlong < -edge || targetAlong > edge)
    {
        direction = -direction;
        const float lane = trafficLaneOffset(axis, direction);
        if (!landscape.sampleRoad(axis, line, along, lane, location) ||
            carBlocked(location.x, location.z, index, axis, line, direction))
            return;
        targetAlong = direction == 1
                          ? ceilf(along / spacing) * spacing
                          : floorf(along / spacing) * spacing;
    }
    const float lane = trafficLaneOffset(axis, direction);
    RoadLocation target;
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

void PicoGTA::spawnPerson(int index)
{
    if (index < 0 || index >= PICO_GTA_PERSON_COUNT || !people[index] || !player)
        return;

    Pedestrian *person = people[index];
    const float offset = (float)cityMap.nextRandom(41) - 20.0f;
    int direction = cityMap.nextRandom(2) == 0 ? -1 : 1;
    const int roll = (int)cityMap.nextRandom(4);
    const float edge = Landscape::WORLD_HALF - 4.0f;
    const float spacing = Landscape::ROAD_SPACING;
    int axis = 0;
    int line = 0;
    float along = 0.0f;
    float sidewalk = 0.0f;
    if (roll < 2)
    {
        axis = 0;
        line = cityMap.gridIndex(player->position.x, Landscape::ROAD_SPACING,
                                 CITY_GRID_LIMIT);
        sidewalk = roll == 0 ? -Landscape::SIDEWALK_OFFSET
                             : Landscape::SIDEWALK_OFFSET;
        along = clampFloat(player->position.y + offset, -edge, edge);
    }
    else
    {
        axis = 1;
        line = cityMap.gridIndex(player->position.y, Landscape::ROAD_SPACING,
                                 CITY_GRID_LIMIT);
        sidewalk = roll == 2 ? -Landscape::SIDEWALK_OFFSET
                             : Landscape::SIDEWALK_OFFSET;
        along = clampFloat(player->position.x + offset, -edge, edge);
    }

    RoadLocation location;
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
    RoadLocation target;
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
    person->set3DSpriteRotation(
        atan2f(directionZ, directionX) - cityPi * 0.5f);
    person->is_visible = true;
}

void PicoGTA::updatePlayer(Player *activePlayer, Game *game)
{
    if (!activePlayer || !game || multiplayerView != VIEW_GAME)
        return;

    updateMessage();
    if (wasInputPressed(INPUT_KEY_CENTER))
        toggleCar(activePlayer);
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
    landscape.update(activePlayer);
}

void PicoGTA::walkPlayer(Player *activePlayer, Game *game)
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

    // Player direction drives the camera heading
    activePlayer->direction.x = aim_x;
    activePlayer->direction.y = aim_y;
    activePlayer->set3DSpriteRotation(heading - cityPi * 0.5f);
    updateCameraDistance();
}

void PicoGTA::driveCar(Player *activePlayer, Game *game)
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
    const float movementSpeed =
        speed * clampFloat(1.0f - grade * 0.25f, 0.85f, 1.15f);
    const float nextX = oldX + dx * movementSpeed;
    const float nextZ = oldZ + dz * movementSpeed;
    if (!landscape.blocked(nextX, nextZ, true, oldX, oldZ) &&
        !carBlocked(nextX, nextZ, PICO_GTA_TRAFFIC_COUNT))
    {
        activePlayer->position_set(nextX, nextZ);
    }
    else
    {
        if (!landscape.blocked(nextX, oldZ, true, oldX, oldZ) &&
            !carBlocked(nextX, oldZ, PICO_GTA_TRAFFIC_COUNT))
            activePlayer->position_set(nextX, oldZ);
        else if (!landscape.blocked(oldX, nextZ, true, oldX, oldZ) &&
                 !carBlocked(oldX, nextZ, PICO_GTA_TRAFFIC_COUNT))
            activePlayer->position_set(oldX, nextZ);
        speed *= 0.25f;
    }

    // Player direction drives the camera heading
    activePlayer->direction.x = aim_x;
    activePlayer->direction.y = aim_y;
    activePlayer->plane.x = -0.72f;
    activePlayer->plane.y = 0.0f;
    activePlayer->set3DSpriteRotation(atan2f(dz, dx) - cityPi * 0.5f);
    updateCameraDistance();
}

void PicoGTA::toggleCar(Player *activePlayer)
{
    if (!activePlayer || !playerCar)
        return;
    if (inCar)
    {
        inCar = false;
        speed = 0.0f;
        activePlayer->is_visible = true;
        // Step out behind the car along its heading.
        const float exitX =
            playerCar->position.x - cosf(heading) * Vehicle::VEHICLE_LENGTH * 0.5f;
        const float exitZ =
            playerCar->position.y - sinf(heading) * Vehicle::VEHICLE_LENGTH * 0.5f;
        if (!landscape.blocked(exitX, exitZ, false, playerCar->position.x,
                               playerCar->position.y) &&
            !carBlocked(exitX, exitZ, -1))
            activePlayer->position_set(exitX, exitZ);
        else
            activePlayer->position_set(playerCar->position);
        activePlayer->set3DSpriteRotation(
            atan2f(sinf(heading), cosf(heading)) - cityPi * 0.5f);
        playerCar->is_visible = true;
        setMessage("Walk mode", 60);
    }
    else
    {
        const float reach = Vehicle::VEHICLE_LENGTH * 0.5f + 1.0f;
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

void PicoGTA::syncPlayerCar(Player *activePlayer)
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
            : cameraDistance;
}

void PicoGTA::updateTraffic(Vehicle *car)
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
    const float spacing = Landscape::ROAD_SPACING;
    const float edge = Landscape::WORLD_HALF - 4.0f;
    const float oldX = car->position.x;
    const float oldZ = car->position.y;
    float along = axis == 0 ? oldZ : oldX;
    float lane = trafficLaneOffset(axis, direction);
    RoadLocation current;
    if (!landscape.sampleRoad(axis, line, along, lane, current))
    {
        spawnTraffic(index);
        return;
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
    const float step = trafficSpeed * clampFloat(1.0f - grade * 0.25f, 0.85f, 1.15f);
    float nextAlong = along + direction * step;
    RoadLocation next;
    bool canMove =
        landscape.sampleRoad(axis, line, nextAlong, lane, next) &&
        !landscape.blocked(next.x, next.z, true, oldX, oldZ) &&
        !carBlocked(next.x, next.z, index, axis, line, direction);
    float targetAlong = axis == 0 ? car->end_position.y : car->end_position.x;

    if (!canMove)
    {
        direction = -direction;
        lane = trafficLaneOffset(axis, direction);
        nextAlong = along + direction * step;
        canMove =
            landscape.sampleRoad(axis, line, nextAlong, lane, next) &&
            !landscape.blocked(next.x, next.z, true, oldX, oldZ) &&
            !carBlocked(next.x, next.z, index, axis, line, direction);
        if (!canMove)
        {
            nextAlong = along;
            if (!landscape.sampleRoad(axis, line, nextAlong, lane, next))
            {
                spawnTraffic(index);
                return;
            }
        }

        targetAlong = direction > 0
                          ? ceilf(along / spacing) * spacing
                          : floorf(along / spacing) * spacing;
        if (fabsf(targetAlong - along) < 0.001f)
            targetAlong += direction * spacing;
        if (targetAlong < -edge || targetAlong > edge)
            targetAlong = along;
        RoadLocation target;
        if (landscape.sampleRoad(axis, line, targetAlong, lane, target))
            car->setTarget(target.x, target.z);
    }
    else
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
            const int choice = (int)(roll % 4);
            int newAxis = axis;
            int newLine = line;
            int newDirection = direction;
            float newAlong = nextAlong;
            float newTargetAlong = nextAlong;
            if (choice == 0 || choice == 1)
            {
                const int ahead = choice == 0 ? direction : -direction;
                newDirection = ahead;
                newTargetAlong = (intersection + newDirection) * spacing;
                if (newTargetAlong < -edge || newTargetAlong > edge)
                {
                    newDirection = -direction;
                    newTargetAlong = (intersection + newDirection) * spacing;
                }
            }
            else
            {
                newDirection = choice == 2 ? direction : -direction;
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

            RoadLocation target;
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

    car->setTrafficState(index, axis, line, direction, trafficSpeed);
    car->position_set(next.x, next.z);
    landscape.applyRoadElevation(car);

    RoadLocation facing;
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
    else if (offsetX > Landscape::CITY_FIELD_OF_VIEW + 8.0f ||
             offsetZ > Landscape::CITY_FIELD_OF_VIEW + 8.0f)
    {
        car->is_visible = false;
    }
    else
    {
        car->is_visible = true;
    }
}

void PicoGTA::updatePerson(Pedestrian *person)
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
    const bool sidestepping = person->isSidestepping();
    float forwardStep = speed;
    if (sidestepping)
    {
        const float remaining = vertical
                                    ? absoluteFloat(tz - positionZ)
                                    : absoluteFloat(tx - positionX);
        if (remaining < forwardStep)
            forwardStep = remaining;
    }

    const int roadAxis = vertical ? 0 : 1;
    const float roadAlong = vertical ? positionZ : positionX;
    const float roadAcross = vertical ? positionX : positionZ;
    int roadLine = (int)roundf(roadAcross / Landscape::ROAD_SPACING);
    if (roadLine < -Map::ROAD_GRID_LIMIT)
        roadLine = -Map::ROAD_GRID_LIMIT;
    else if (roadLine > Map::ROAD_GRID_LIMIT)
        roadLine = Map::ROAD_GRID_LIMIT;
    const float roadDirection =
        (vertical ? directionZ : directionX) >= 0.0f ? 1.0f : -1.0f;
    float sidewalkLane = 0.0f;
    RoadLocation pathNext;
    bool pathStepValid = false;
    const bool followsRoad = person->getLeg() == 0 && !sidestepping;
    if (followsRoad)
    {
        RoadLocation center;
        if (landscape.sampleRoad(roadAxis, roadLine, roadAlong, 0.0f, center))
        {
            const float crossOffset =
                vertical ? positionX - center.x : positionZ - center.z;
            sidewalkLane = crossOffset >= 0.0f
                               ? Landscape::SIDEWALK_OFFSET
                               : -Landscape::SIDEWALK_OFFSET;
            RoadLocation currentPath;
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
    const float sidestepDistance = 0.90f;
    if (sidestepping)
    {
        const float offset = person->getSidestepOffset();
        if (offset < sidestepDistance)
        {
            sidestepChange = speed < sidestepDistance - offset
                                 ? speed
                                 : sidestepDistance - offset;
            stepX = rightX * sidestepChange;
            stepZ = rightZ * sidestepChange;
        }
        else
        {
            const float returnAmount = speed < offset ? speed : offset;
            const float returnX = positionX + directionX * forwardStep - rightX * returnAmount;
            const float returnZ = positionZ + directionZ * forwardStep - rightZ * returnAmount;
            int returnBlocker = -1;
            if (!landscape.blocked(returnX, returnZ, false, positionX, positionZ) &&
                !personBlocked(returnX, returnZ, index, positionX, positionZ, returnBlocker))
            {
                sidestepChange = -returnAmount;
                stepX = directionX * forwardStep + rightX * sidestepChange;
                stepZ = directionZ * forwardStep + rightZ * sidestepChange;
            }
        }
    }

    float x = positionX + stepX;
    float z = positionZ + stepZ;

    const bool reached = !sidestepping &&
                         (vertical
                              ? ((directionZ > 0.0f && z >= tz) ||
                                 (directionZ < 0.0f && z <= tz))
                              : ((directionX > 0.0f && x >= tx) ||
                                 (directionX < 0.0f && x <= tx)));
    if (reached && followsRoad)
    {
        RoadLocation endpoint;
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
        const float edge = Landscape::WORLD_HALF - 4.0f;
        const float spacing = Landscape::ROAD_SPACING;
        if (person->getLeg() == 1)
        {
            // crossing leg finished; begin new walking leg
            const int side = (int)(cityMap.cellHash(index, person->getTurnCount(), 9) % 2) == 0
                                 ? -1
                                 : 1;
            if (vertical)
            {
                const int v = (int)(x / spacing + (x > 0.0f ? 0.5f : -0.5f));
                ndx = (float)side;
                ndz = 0.0f;
                nx = (v + side) * spacing;
            }
            else
            {
                const int w = (int)(z / spacing + (z > 0.0f ? 0.5f : -0.5f));
                ndz = (float)side;
                ndx = 0.0f;
                nz = (w + side) * spacing;
            }
            if (nx < -edge || nx > edge || nz < -edge || nz > edge)
            {
                ndx = -ndx;
                ndz = -ndz;
                if (vertical)
                {
                    const int v = (int)(x / spacing + (x > 0.0f ? 0.5f : -0.5f));
                    nx = (v - side) * spacing;
                }
                else
                {
                    const int w = (int)(z / spacing + (z > 0.0f ? 0.5f : -0.5f));
                    nz = (w - side) * spacing;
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
                nz = w * spacing + side * Landscape::SIDEWALK_OFFSET;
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
                nx = v * spacing + side * Landscape::SIDEWALK_OFFSET;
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

        person->setDirection(ndx, ndz);
        person->setTarget(nx, nz);
        person->setLeg(nleg);
        person->setTurnCount(person->getTurnCount() + 1);
        person->set3DSpriteRotation(atan2f(ndz, ndx) - cityPi * 0.5f);
    }

    int blockingPerson = -1;
    if (landscape.blocked(x, z, false, positionX, positionZ) ||
        personBlocked(x, z, index, positionX, positionZ, blockingPerson))
    {
        if (blockingPerson >= 0)
        {
            if (!sidestepping)
                person->startSidestep();
            return;
        }
        person->cancelSidestep();
        person->keepOnSidewalk();
        return;
    }

    person->position_set(x, z);
    landscape.applyRoadElevation(person);
    if (followsRoad && pathStepValid && !reached)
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
    const float edge = Landscape::WORLD_HALF - 4.0f;
    if (offsetX > recycleDistance || offsetZ > recycleDistance ||
        x < -edge || x > edge || z < -edge || z > edge)
    {
        spawnPerson(index);
        return;
    }
    if (offsetX > Landscape::CITY_FIELD_OF_VIEW + 8.0f ||
        offsetZ > Landscape::CITY_FIELD_OF_VIEW + 8.0f)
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
    drawFillRect(canvas, 0, 0, width, horizon, Landscape::COLOR_SKY);
    drawFillRect(canvas, 0, horizon, width, height - horizon, Landscape::COLOR_GROUND);
    drawFillRect(canvas, 0, horizon - roofBand, width, roofBand, Landscape::COLOR_ROOF);
}

void PicoGTA::drawHud(Draw *canvas)
{
    if (!canvas || !engine || !player)
        return;
    const Vector size = canvas->getDisplaySize();
    const int width = (int)size.x;

    if (messageTimer > 0 && message[0])
    {
        const int x = width / 2 - scaleX(canvas, (float)textWidth(canvas, message) / 2.0f);
        const int y = (int)size.y / 2 - scaleY(canvas, 4.0f);
        drawText(canvas, x, y, message, Landscape::COLOR_LINE);
    }

    drawMinimap(canvas);
    if (multiplayerConnectionState == CONNECTION_ACTIVE)
    {
        char label[32];
        snprintf(label, sizeof(label), "ONLINE %d", remotePlayerCount + 1);
        drawText(canvas, scaleX(canvas, 3.0f), scaleY(canvas, 19.0f), label,
                 Landscape::COLOR_LINE);
    }
}

void PicoGTA::drawMinimap(Draw *canvas)
{
    if (!canvas || !player)
        return;
    const Vector screen = canvas->getDisplaySize();
    const int width = (int)screen.x;
    const int size = scaleY(canvas, minimapSize);
    if (size <= 0)
        return;
    const int left = width - size - scaleX(canvas, 3.0f);
    const int top = scaleY(canvas, 19.0f);
    const float centerX = (float)player->position.x;
    const float centerZ = (float)player->position.y;
    const float step = size / (minimapRange * 2.0f);
    const float middleX = left + size * 0.5f;
    const float middleZ = top + size * 0.5f;
    const int thickness = maxFloat(1.0f, (float)scaleY(canvas, 2.0f));
    drawFillRect(canvas, left, top, size, size, Landscape::COLOR_BLACK);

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

    const float spacing = Landscape::ROAD_SPACING;
    for (int axis = 0; axis < 2; ++axis)
    {
        const float across = axis == 0 ? centerX : centerZ;
        const float alongCenter = axis == 0 ? centerZ : centerX;
        int firstLine = (int)ceilf(
            (across - minimapRange - Map::ROAD_BEND_AMPLITUDE - 4.0f) / spacing);
        int lastLine = (int)floorf(
            (across + minimapRange + Map::ROAD_BEND_AMPLITUDE + 4.0f) / spacing);
        if (firstLine < -Map::ROAD_GRID_LIMIT)
            firstLine = -Map::ROAD_GRID_LIMIT;
        if (lastLine > Map::ROAD_GRID_LIMIT)
            lastLine = Map::ROAD_GRID_LIMIT;

        int firstSegment =
            (int)floorf((alongCenter - minimapRange) / spacing) - 1;
        int lastSegment =
            (int)floorf((alongCenter + minimapRange) / spacing) + 1;
        if (firstSegment < -Map::ROAD_GRID_LIMIT)
            firstSegment = -Map::ROAD_GRID_LIMIT;
        if (lastSegment >= Map::ROAD_GRID_LIMIT)
            lastSegment = Map::ROAD_GRID_LIMIT - 1;

        for (int line = firstLine; line <= lastLine; ++line)
        {
            for (int segment = firstSegment; segment <= lastSegment; ++segment)
            {
                const float start = segment * spacing;
                RoadLocation previous;
                if (!landscape.sampleRoad(axis, line, start, 0.0f, previous))
                    continue;
                const int firstStep = previous.type == Map::RoadSegmentType::BEND
                                          ? 1
                                          : Map::ROAD_PROFILE_STEPS - 1;
                for (int stepIndex = firstStep; stepIndex <= Map::ROAD_PROFILE_STEPS; ++stepIndex)
                {
                    const float along =
                        start + spacing * stepIndex / Map::ROAD_PROFILE_STEPS;
                    RoadLocation next;
                    if (!landscape.sampleRoad(axis, line, along, 0.0f, next))
                        continue;
                    const uint16_t color =
                        next.type == Map::RoadSegmentType::HILL
                            ? Landscape::COLOR_LINE
                            : Landscape::COLOR_HORIZON;
                    drawRoadLine(previous.x, previous.z, next.x, next.z, color);
                    previous = next;
                }
            }
        }
    }

    for (int i = 0; i < landscape.getBuildingCount(); ++i)
    {
        const Building *building = landscape.getBuilding(i);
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
                     Landscape::COLOR_SIDEWALK);
    }

    drawOutlineRect(canvas, left, top, size, size, Landscape::COLOR_HORIZON);
    const int dot = maxFloat((float)scaleY(canvas, 3.0f), 2.0f);
    const int tip = dot + scaleY(canvas, 3.0f);
    drawFillRect(canvas,
                 (int)(middleX + cosf(heading) * tip - 1.0f),
                 (int)(middleZ + sinf(heading) * tip - 1.0f),
                 2, 2, Landscape::COLOR_LINE);
    drawFillRect(canvas, (int)(middleX - dot / 2.0f),
                 (int)(middleZ - dot / 2.0f), dot, dot, Landscape::COLOR_PLAYER);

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
             (int)floorf(centerX / Landscape::ROAD_SPACING),
             (int)floorf(centerZ / Landscape::ROAD_SPACING));
    drawText(canvas, left, top + size + scaleY(canvas, 2.0f),
             coordinates, Landscape::COLOR_LINE);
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
    const int footerY = height - lineHeight - scaleY(draw, 2.0f);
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
            // full city map
            const float extent = Landscape::WORLD_HALF + Map::ROAD_BEND_AMPLITUDE;
            const float mapScale =
                minFloat((float)contentWidth, (float)height) / (extent * 2.0f);
            const float mapCenterX = contentWidth * 0.5f;
            const float mapCenterZ = height * 0.5f;
            drawFillRect(draw, 0, 0, contentWidth, height, Landscape::COLOR_GROUND);
            auto plotRoadPixel = [&](int x, int z)
            {
                if (x >= 0 && x < contentWidth && z >= 0 && z < height)
                    drawFillRect(draw, x, z, 1, 1, Landscape::COLOR_ROAD);
            };
            auto drawRoadLine = [&](float x0, float z0, float x1, float z1)
            {
                int pixelX = (int)roundf(mapCenterX + x0 * mapScale);
                int pixelZ = (int)roundf(mapCenterZ + z0 * mapScale);
                const int endX = (int)roundf(mapCenterX + x1 * mapScale);
                const int endZ = (int)roundf(mapCenterZ + z1 * mapScale);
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
                    plotRoadPixel(pixelX, pixelZ);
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
            const float spacing = Landscape::ROAD_SPACING;
            for (int axis = 0; axis < 2; ++axis)
            {
                for (int line = -Map::ROAD_GRID_LIMIT; line <= Map::ROAD_GRID_LIMIT; ++line)
                {
                    for (int segment = -Map::ROAD_GRID_LIMIT; segment < Map::ROAD_GRID_LIMIT; ++segment)
                    {
                        const float start = segment * spacing;
                        RoadLocation previous;
                        if (!landscape.sampleRoad(axis, line, start, 0.0f, previous))
                            continue;
                        int step = previous.type == Map::RoadSegmentType::BEND
                                       ? 1
                                       : Map::ROAD_PROFILE_STEPS - 1;
                        for (; step <= Map::ROAD_PROFILE_STEPS; ++step)
                        {
                            RoadLocation next;
                            if (!landscape.sampleRoad(axis, line,
                                                      start + spacing * step / Map::ROAD_PROFILE_STEPS,
                                                      0.0f, next))
                                continue;
                            drawRoadLine(previous.x, previous.z, next.x, next.z);
                            previous = next;
                        }
                    }
                }
            }
            for (int i = 0; i < landscape.getBuildingCount(); ++i)
            {
                const Building *building = landscape.getBuilding(i);
                if (!building)
                    continue;
                int x0 = (int)roundf(mapCenterX + (building->x - building->halfWidth) * mapScale);
                int z0 = (int)roundf(mapCenterZ + (building->z - building->halfDepth) * mapScale);
                const int x1 = (int)roundf(mapCenterX + (building->x + building->halfWidth) * mapScale);
                const int z1 = (int)roundf(mapCenterZ + (building->z + building->halfDepth) * mapScale);
                if (x0 < 0)
                    x0 = 0;
                if (z0 < 0)
                    z0 = 0;
                if (x1 > x0 && z1 > z0)
                    drawFillRect(draw, x0, z0, x1 - x0, z1 - z0,
                                 building->isHouse ? Landscape::COLOR_ROOF
                                                   : Landscape::COLOR_GLASS);
            }
            if (player)
            {
                const int dot = 3;
                drawFillRect(draw,
                             (int)roundf(mapCenterX + player->position.x * mapScale) - dot / 2,
                             (int)roundf(mapCenterZ + player->position.y * mapScale) - dot / 2,
                             dot, dot, Landscape::COLOR_PLAYER);
            }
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
            if (multiplayerSelection == i)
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

    if (multiplayerView != VIEW_MENU)
        return;

    if (!multiplayerMenuOriginTitle)
    {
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
        if (key == INPUT_KEY_UP || key == INPUT_KEY_DOWN)
            multiplayerSelection =
                (multiplayerSelection + (key == INPUT_KEY_UP ? 2 : 1)) % 3;
        else if (key == INPUT_KEY_CENTER)
        {
            if (multiplayerSelection == 1)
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
        printf("Server response: %s\n", response);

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
    if (parsed.x < -Landscape::WORLD_HALF || parsed.x > Landscape::WORLD_HALF ||
        parsed.z < -Landscape::WORLD_HALF || parsed.z > Landscape::WORLD_HALF ||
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

    Vehicle *car = ENGINE_MEM_NEW Vehicle(
        this, remoteCarNames[slot], Vector(0.0f, 0.0f),
        color, VEHICLE_REMOTE_CAR,
        static_cast<VehicleModel>((slot + 1) % VEHICLE_MODEL_COUNT),
        (slot + 1) % VEHICLE_TEXTURE_VARIANT_COUNT);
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
