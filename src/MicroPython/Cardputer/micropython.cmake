# Cardputer ESP32-S3 MicroPython C modules.
# This file is copied to ports/esp32/modules/cardputer/ during the build.

# Identify Cardputer in shared modules (for board ID/capability flags).
add_compile_definitions(CARDPUTER)
if("$ENV{CARDPUTER_VARIANT}" STREQUAL "original")
    add_compile_definitions(CARDPUTER_ORIGINAL)
    list(APPEND MICROPY_DEF_BOARD CARDPUTER_ORIGINAL)
endif()
# Ensure core ESP32 port sources (including shared TinyUSB) also see CARDPUTER.
list(APPEND MICROPY_DEF_BOARD CARDPUTER)

# ESP-NimBLE returns the descriptor store result directly to the peer.
target_sources(usermod INTERFACE ${CMAKE_CURRENT_LIST_DIR}/ble_cccd.c)
target_link_options(usermod INTERFACE "-Wl,--wrap=ble_store_delete_cccd")

# Include Cardputer-specific C modules.
include(${CMAKE_CURRENT_LIST_DIR}/lcd/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/keyboard/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/battery/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/sd/micropython.cmake)

# Include JPEGDEC folder
include_directories(${CMAKE_CURRENT_LIST_DIR}/../JPEGDEC/src)

# Include Picoware modules
include(${CMAKE_CURRENT_LIST_DIR}/../auto_complete/micropython.cmake)
set(ESP32 TRUE)
include(${CMAKE_CURRENT_LIST_DIR}/../audio/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../c/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../engine/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../font/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../input/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../jpeg/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../jsmn/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../lcd/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../log/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../micropython/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../mjs/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../mmbasic/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../picoware_boards/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../response/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../textbox/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../usb_video/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../vector/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../video/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../view/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../view_manager/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../vt/micropython.cmake)

# Network modules (HTTP, WebSocket)
include(${CMAKE_CURRENT_LIST_DIR}/../http/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../websocket/micropython.cmake)

# Game modules
include(${CMAKE_CURRENT_LIST_DIR}/../ghouls/micropython.cmake)
