# Add the engine C module

add_library(usermod_engine INTERFACE)

target_sources(usermod_engine INTERFACE
    ${CMAKE_CURRENT_LIST_DIR}/billboard_mp.cpp
    ${CMAKE_CURRENT_LIST_DIR}/camera_mp.cpp
    ${CMAKE_CURRENT_LIST_DIR}/engine_mp.cpp
    ${CMAKE_CURRENT_LIST_DIR}/entity_mp.cpp
    ${CMAKE_CURRENT_LIST_DIR}/game_mp.cpp
    ${CMAKE_CURRENT_LIST_DIR}/image_mp.cpp
    ${CMAKE_CURRENT_LIST_DIR}/level_mp.cpp
    ${CMAKE_CURRENT_LIST_DIR}/scenery_mp.cpp
    ${CMAKE_CURRENT_LIST_DIR}/sound_mp.cpp
    ${CMAKE_CURRENT_LIST_DIR}/sprite3d_mp.cpp
    ${CMAKE_CURRENT_LIST_DIR}/triangle3d_mp.cpp
    ${CMAKE_CURRENT_LIST_DIR}/pico-game-engine/engine/billboard.cpp
    ${CMAKE_CURRENT_LIST_DIR}/pico-game-engine/engine/draw.cpp
    ${CMAKE_CURRENT_LIST_DIR}/pico-game-engine/engine/entity.cpp
    ${CMAKE_CURRENT_LIST_DIR}/pico-game-engine/engine/game.cpp
    ${CMAKE_CURRENT_LIST_DIR}/pico-game-engine/engine/image.cpp
    ${CMAKE_CURRENT_LIST_DIR}/pico-game-engine/engine/level.cpp
    ${CMAKE_CURRENT_LIST_DIR}/pico-game-engine/engine/sound.cpp
    ${CMAKE_CURRENT_LIST_DIR}/pico-game-engine/engine/sprite3d.cpp
    ${CMAKE_CURRENT_LIST_DIR}/pico-game-engine/engine/triangle3d.cpp
    ${CMAKE_CURRENT_LIST_DIR}/pico-game-engine/engine/vector.cpp
)

target_include_directories(usermod_engine INTERFACE
    ${CMAKE_CURRENT_LIST_DIR}
)

target_link_libraries(usermod INTERFACE usermod_engine)
