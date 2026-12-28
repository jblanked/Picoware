#pragma once
#include <stddef.h>
#include <stdint.h>
#include "config.hpp"
#include "pico-game-engine/engine/engine.hpp"
#include "general.hpp"
#include "landscape.hpp"
#include "map.hpp"
#include "pedestrian.hpp"
#include "player.hpp"
#include "sound.hpp"
#include "time.hpp"
#include "traffic_light.hpp"
#include "vehicle.hpp"
#include "weapon.hpp"
#include "world.hpp"

class PicoGTA
{
public:
    PicoGTA(const char *username, const char *password);
    ~PicoGTA();

    void drawBackground(Draw *canvas);
    void drawSupportingHill(const Entity &actor, Draw *canvas, Game *game)
    {
        landscape.drawSupportingHill(actor, canvas, game);
    }
    void drawHud(Draw *canvas);
    void endGame();
    void equipWeapon(PicoGTAWeapon *weapon);
    int getCurrentInput() const { return lastInput; }
    Draw *getDraw() const { return draw; }
    GameEngine *getEngine() const { return engine; }
    Game *getGame() const;
    PicoGTATime *getGameTime() const { return gameTime; }
    PicoGTAPlayer *getPlayer() const { return player; }
    bool initDraw();
    bool isActive() const { return shouldExit == false; }
    bool isRunning() const { return isGameRunning; }
    bool hasEquippedWeapon() const { return equippedWeapon != nullptr; }
    void resetInput();
    void run();
    void update();
    void tickWorld();
    void tickColdSpawner();
    void updatePerson(PicoGTAPedestrian *person);
    void recyclePoolEntities();
    void updatePlayer(PicoGTAPlayer *player, Game *game);
    void updateTraffic(PicoGTAVehicle *car);
    void setMessage(const char *message, int frames);
    void spawnTraffic(int index);
    bool spawnTrafficLights(Level *level); // creates the pooled traffic lights
    void placeTrafficLights();             // moves them to the intersections around the player
    uint32_t getFrameClock() const { return frameClock; }
    bool trafficLightStop(int axis, int line, float along, float targetAlong,
                          int direction, float &stopAlong) const;
    PicoGTATrafficLightState trafficLightState(int axis, int line,
                                               float targetAlong) const;
    bool playerLightIsRed(float x, float z, float directionX,
                          float directionZ) const;
    bool playerLightIsYellow(float x, float z, float directionX,
                             float directionZ) const;
    bool wasInputPressed(int key) const { return inputPressed && lastInput == key; }

private:
    friend class PicoGTAPedestrian;
    friend class PicoGTAProjectile;
    friend class PicoGTATrafficLight;

    enum
    {
        CITY_GRID_LIMIT = PicoGTAMap::ROAD_GRID_LIMIT,
        HTTP_RESPONSE_SIZE = 2048,
        MAX_LOBBIES = 4,
        MAX_LOBBY_ID_LENGTH = 100,
        MAX_PLAYER_ID_LENGTH = 100,
        MAX_REMOTE_PLAYERS = 3,
        MULTIPLAYER_CONNECT_TIMEOUT_MS = 30000,
        MULTIPLAYER_MAX_MESSAGES_PER_FRAME = 8,
        MULTIPLAYER_REMOTE_TIMEOUT_FRAMES = 900,
        MULTIPLAYER_SEND_INTERVAL_FRAMES = 6,
        MULTIPLAYER_PACKET_SIZE = 161,
#ifndef PICO_GTA_PERSON_COUNT
        PICO_GTA_PERSON_COUNT = 8,
#endif
#ifndef PICO_GTA_TRAFFIC_COUNT
        PICO_GTA_TRAFFIC_COUNT = 6,
#endif
        TRAFFIC_SPAWN_ATTEMPTS = 16
    };

    enum HttpAction
    {
        REQUEST_NONE,
        REQUEST_LIST,
        REQUEST_CREATE,
        REQUEST_JOIN,
        REQUEST_REMOVE
    };

    struct Lobby
    {
        char id[MAX_LOBBY_ID_LENGTH + 1];
        int maxPlayers;
        int playerCount;
    };

    enum MultiplayerConnectionState
    {
        CONNECTION_IDLE,
        CONNECTION_CONNECTING,
        CONNECTION_ACTIVE,
        CONNECTION_LOST,
        CONNECTION_LEAVING,
        CONNECTION_ERROR
    };

    enum MultiplayerView
    {
        VIEW_TITLE,
        VIEW_MENU,
        VIEW_MAP,
        VIEW_LOBBIES,
        VIEW_PENDING,
        VIEW_ERROR,
        VIEW_GAME
    };

    struct ParsedMultiplayerMessage
    {
        float heading;
        bool inCar;
        bool leave;
        char playerId[MAX_PLAYER_ID_LENGTH + 1];
        float x;
        float z;
    };

    struct RemotePlayer
    {
        bool active;
        PicoGTAVehicle *car;
        uint16_t color;
        char id[MAX_PLAYER_ID_LENGTH + 1];
        uint32_t lastSeenFrame;
        Entity *player;
    };

    float absoluteFloat(float value) const;
    bool appendPacketBytes(uint8_t *output, size_t capacity,
                          size_t &position, const void *bytes,
                          size_t count) const;
    bool addEntityToLevel(Level *level, Entity *entity) const;
    bool appendJsonQuoted(char *output, size_t capacity, size_t &position,
                          const char *text) const;
    static void backgroundRender(Entity *entity, Draw *canvas, Game *game, void *context);
    bool beginMultiplayerRequest(HttpAction action, const char *payload = nullptr);
    bool carBlocked(float x, float z, int skipIndex,
                    int trafficAxis = -1, int trafficLine = 0,
                    int trafficDirection = 0) const;
    int trafficCarBlocker(float x, float z, int skipIndex,
                          int trafficAxis, int trafficLine,
                          int trafficDirection) const;
    int trafficAheadBlocker(float x, float z, int skipIndex,
                            int trafficAxis, int trafficLine,
                            int trafficDirection) const;
    float trafficLaneOffset(int axis, int direction) const;
    bool personBlocked(float x, float z, int skipIndex,
                       float fromX, float fromZ, int &blockingPerson) const;
    float clampFloat(float value, float lower, float upper) const;
    int clampInt(int value, int lower, int upper) const;
    void connectMultiplayer();
    bool copyText(char *destination, size_t capacity, const char *source) const;
    void createMultiplayerLobby();
    RemotePlayer *createRemotePlayer(const char *playerId);
    void drawCenteredText(Draw *canvas, int y, const char *text, uint16_t color) const;
    void drawFillRect(Draw *canvas, int x, int y, int width, int height,
                      uint16_t color) const;
    void drawFullScreenMenu();
    void drawGroundShadow(Draw *canvas, const Camera &camera, const Vector &light,
                          float x, float z, float ground, float halfX, float halfZ, float height) const;
    void drawPlayerShadow(Draw *canvas, const Camera &camera, const Vector &light) const;
    struct HillReceiver
    {
        const Sprite3D &mesh;
        const Vector &minimum;
        const Vector &maximum;
    };
    void drawSceneShadows(Draw *canvas, const Camera &camera, const Vector &light,
                          const HillReceiver *hill) const;
    void drawActorShadow(Draw *canvas, const Camera &camera, const Vector &light,
                         const Entity *actor, const HillReceiver *hill) const;
    void drawGroundShadows(Draw *canvas, Game *game);
    static void drawHillShadows(void *context, Draw *canvas, const Camera &camera,
                                const Sprite3D &hill, const Vector &minimum, const Vector &maximum);
    void drawCityMap(int left, int top, int size, float centerX, float centerZ, float range);
    void drawMapRoads(Draw *canvas, int left, int top, int size, float centerX,
                      float centerZ, float range, int thickness);
    void drawMinimap(Draw *canvas);
    void drawOptions(const char *const *options, int count, int selection,
                     int firstY, int lineHeight);
    void drawOutlineRect(Draw *canvas, int x, int y, int width, int height,
                         uint16_t color) const;
    void drawText(Draw *canvas, int x, int y, const char *text, uint16_t color) const;
    void driveCar(PicoGTAPlayer *player, Game *game);
    bool ensureMultiplayerPlayerId();
    void fetchMultiplayerLobbies();
    void finishMultiplayerLeave(const char *error = nullptr);
    int fontHeight() const;
    bool formatFloatAscii(char *output, size_t capacity, float value) const;
    bool getJsonInt(const char *key, const char *json, int &value) const;
    bool getJsonString(const char *key, const char *json, char *output,
                       size_t capacity) const;
    void getServerError(const char *json, char *error, size_t capacity);
    void handleMenuInput();
    bool hasJsonObjectShape(const char *text) const;
    void joinMultiplayerLobby(const char *lobbyId);
    void leaveMultiplayer(bool exitAfter, const char *notice = nullptr);
    float maxFloat(float left, float right) const;
    float minFloat(float left, float right) const;
    bool packMultiplayerMessage(const char *playerId, const char *type,
                                float x, float z, float heading, bool inCar,
                                uint8_t *output, size_t capacity,
                                size_t &length) const;
    bool parseDecimalInt(const char *text, int &value) const;
    bool parseFloatBytes(const uint8_t *text, size_t length,
                        float &value) const;
    bool parseMultiplayerMessage(const uint8_t *message, size_t length,
                                 ParsedMultiplayerMessage &parsed) const;
    bool playerLightApproach(float x, float z, float directionX,
                             float directionZ, PicoGTATrafficLightState &state,
                             bool &pastStopLine) const;
    // +1 if the sidewalk side is to the right of travel, -1 if to the left.
    int sidewalkSideSign(float x, float z, float directionX,
                         float directionZ) const;
    void pollMultiplayerHttp();
    void pollMultiplayerWebSocket();
    void processMultiplayerMessage(const uint8_t *message, size_t length);
    void removeAllRemotePlayers();
    void removeRemotePlayer(const char *playerId);
    int scaleX(Draw *canvas, float value) const;
    int scaleY(Draw *canvas, float value) const;
    void setMultiplayerError(const char *message);
    bool canBeKilled(const Entity *entity) const; // only pooled traffic and pedestrians
    void respawnKilled(Entity *entity);           // reuses a killed car or pedestrian elsewhere
    void spawnPerson(int index);
    void spawnWeapon(int index);
    bool startGame();
    void stopGame();
    void syncPlayerCar(PicoGTAPlayer *player);
    void updateEquippedWeapon(PicoGTAPlayer *activePlayer);
    void increaseWeaponAmmo();
    int textWidth(Draw *canvas, const char *text) const;
    void toggleCar(PicoGTAPlayer *player);
    void updateCameraDistance();
    void updateMessage();
    void updateMultiplayer();
    void walkPlayer(PicoGTAPlayer *player, Game *game);

    const float cameraBaseHeight = 2.2f;
    const float cameraDistance = 7.0f;
    const float cameraIndoorDistance = 3.1f;
    const float carAccel = 0.15f;
    const float carBrake = 0.085f;
    const uint16_t carColors[6] = {0xF800, 0xFD20, 0x001F, 0x07FF, 0xF81F, 0x001F};
    const float carFriction = 0.012f;
    const float carMaxReverse = -0.35f;
    const float carMaxSpeed = 1.8f;
    const float carSteer = 0.15f;
    PicoGTAMap cityMap;
    const float cityPi = 3.14159265358979323846f;
    bool dayJustSwitched;
    Draw *draw;
    GameEngine *engine;
    uint32_t frameClock;
    // Only the 2 x 2 intersections around the player can be in view, so four
    // lights (one per road opening) are pooled for each of them.
    static constexpr int TRAFFIC_LIGHT_COUNT = 2 * 2 * 4;
    PicoGTATrafficLight *trafficLights[TRAFFIC_LIGHT_COUNT] = {};
    // axis, corner (x, z) offsets, facing rotation toward the approaching driver.
    // Axis 0 = north-south road; axis 1 = east-west road.
    // Each entry serves one direction on its axis from that corner.
    struct TrafficLightApproach
    {
        int axis;
        float x;
        float z;
        float rotation;
    };
    static constexpr float trafficLightOffset = 4.0f; // one corner per road opening
    static constexpr float trafficLightPi = 3.14159265358979323846f;
    static constexpr TrafficLightApproach trafficLightApproaches[4] = {
        {0, -trafficLightOffset, -trafficLightOffset, 0.0f},                  // southbound, from north-west
        {0, trafficLightOffset, trafficLightOffset, trafficLightPi},          // northbound, from south-east
        {1, -trafficLightOffset, trafficLightOffset, -trafficLightPi * 0.5f}, // eastbound, from south-west
        {1, trafficLightOffset, -trafficLightOffset, trafficLightPi * 0.5f},  // westbound, from north-east
    };
    PicoGTATime *gameTime;
    float heading;
    HttpAction httpAction;
    bool httpRequestActive;
    bool inCar;
    bool inputPressed;
    bool isGameRunning;
    int lastInput;
    int lastWalkKey;
    PicoGTALandscape landscape;
    char message[32];
    int messageTimer;
    const float minimapRange = 44.0f;
    const float minimapSize = 60.0f;
    const char *const multiplayerApi =
        "https://www.jblanked.com/picoware/api/picogta/";
    MultiplayerConnectionState multiplayerConnectionState;
    uint32_t multiplayerConnectStartMillis;
    bool multiplayerExitAfterLeave;
    bool multiplayerExitReady;
    const char *const multiplayerHeaders =
        "{\"Content-Type\":\"application/json\",\"HTTP_USER_AGENT\":\"Pico\","
        "\"Setting\":\"X-Flipper-Redirect\",\"User-Agent\":\"Raspberry Pi Pico W\"}";
    uint32_t multiplayerIdCounter;
    uint32_t multiplayerLastSendFrame;
    char multiplayerLeaveNotice[96];
    Lobby multiplayerLobbies[MAX_LOBBIES];
    int multiplayerLobbyCount;
    char multiplayerLobbyId[MAX_LOBBY_ID_LENGTH + 1];
    int multiplayerLobbyIndex;
    bool multiplayerMenuOriginTitle;
    uint16_t groundShadowColor = 0;
    bool mapFocused = false;
    bool mapDirty = true;
    float mapX = 0.0f;
    float mapZ = 0.0f;
    int mapZoom = 1;
    int multiplayerMenuSub = -1;
    char multiplayerPlayerId[MAX_PLAYER_ID_LENGTH + 1];
    int multiplayerSelection;
    char multiplayerStatus[96];
    char multiplayerTargetLobbyId[MAX_LOBBY_ID_LENGTH + 1];
    MultiplayerView multiplayerView;
    Sprite3D *pedestrianUnitModels[2] = {};
    Sprite3D *pedestrianSharedModels[2] = {};
    Sprite3D *pedestrianOutfitTextures[9] = {};
    Sprite3D *trafficLightModel = nullptr;
    Sprite3D *trafficLightTextures[3] = {};
    const PicoGTAPedestrian *pedestrianPoseOwners[2] = {};
    int pedestrianModelUsers[2] = {};
    int pedestrianOutfitUsers[9] = {};
    const char *const multiplayerWebSocket =
        "wss://www.jblanked.com/ws/picoware/picogta/";
    PicoGTAPedestrian *people[PICO_GTA_PERSON_COUNT];
    float peopleSpeeds[PICO_GTA_PERSON_COUNT];
    const uint16_t personColors[8] = {
        0x001F, 0xF800, 0x07E0, 0xFD20, 0xF81F, 0x001F, 0x07FF, 0xF800};
    const char *const personNames[8] = {
        "Person 1", "Person 2", "Person 3", "Person 4",
        "Person 5", "Person 6", "Female Cop", "Male Cop"};
    PicoGTAPlayer *player;
    PicoGTAVehicle *playerCar;
    PicoGTAWeapon *equippedWeapon;
    PicoGTAWeapon *weapons[PICO_GTA_WEAPON_TYPE_COUNT];
    const float recycleDistance = PicoGTALandscape::CITY_FIELD_OF_VIEW + 32.0f;
    const char *const remoteCarNames[MAX_REMOTE_PLAYERS] = {
        "Online 1 Car", "Online 2 Car", "Online 3 Car"};
    int remotePlayerCount;
    const char *const remotePlayerNames[MAX_REMOTE_PLAYERS] = {
        "Online 1", "Online 2", "Online 3"};
    RemotePlayer remotePlayers[MAX_REMOTE_PLAYERS];
    bool shouldExit;
    float speed;
    float steering;
    float walkAimPending;
    float walkBackHeading;
    bool walkReversing;
    uint32_t lastDownFrame;
    PicoGTAVehicle *traffic[PICO_GTA_TRAFFIC_COUNT];
    PicoGTAWorld world;
    uint32_t nextColdSpawnFrame = 0;
    const char *const trafficNames[6] = {
        "Traffic 1", "Traffic 2", "Traffic 3", "Traffic 4",
        "Police 1", "Police 2"};
    const float trafficOffset = 1.2f;
    const float trafficGap = 1.25f;
    const int trafficSpawnRange = 24;
    const float trafficSpeed = 0.38f;
#ifndef PICO_GTA_TURN_LERP
    const float turnLerp = 0.25f;
#else
    const float turnLerp = PICO_GTA_TURN_LERP;
#endif
#ifndef PICO_GTA_WALK_ACCEL
    const float walkAccel = 0.35f;
#else
    const float walkAccel = PICO_GTA_WALK_ACCEL;
#endif
#ifndef PICO_GTA_WALK_FRICTION
    const float walkFriction = 0.24f;
#else
    const float walkFriction = PICO_GTA_WALK_FRICTION;
#endif
#ifndef PICO_GTA_WALK_SPEED
    const float walkSpeed = 1.4f;
#else
    const float walkSpeed = PICO_GTA_WALK_SPEED;
#endif
#ifndef PICO_GTA_WALK_TURN
    const float walkTurn = 0.2f;
#else
    const float walkTurn = PICO_GTA_WALK_TURN;
#endif
};