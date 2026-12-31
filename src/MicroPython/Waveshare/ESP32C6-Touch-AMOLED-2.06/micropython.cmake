add_compile_definitions(WAVESHARE_C6_2_06)
list(APPEND MICROPY_DEF_BOARD WAVESHARE_C6_2_06)
set(ESP32 TRUE)

# Include Waveshare 2.06 board-specific C modules.
include(${CMAKE_CURRENT_LIST_DIR}/../ESP32S3-Touch-LCD-2.06/lcd/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../ESP32S3-Touch-LCD-2.06/battery/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../ESP32S3-Touch-LCD-2.06/touch/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../ESP32S3-Touch-LCD-2.06/buttons/micropython.cmake)

# Include JPEGDEC folder
include_directories(${CMAKE_CURRENT_LIST_DIR}/../../JPEGDEC/src)

# Include Picoware modules
include(${CMAKE_CURRENT_LIST_DIR}/../../auto_complete/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../audio/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../c/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../engine/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../font/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../input/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../jpeg/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../jsmn/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../lcd/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../log/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../micropython/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../mjs/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../mmbasic/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../picoware_boards/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../response/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../textbox/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../usb_video/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../vector/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../video/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../view/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../view_manager/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../vt/micropython.cmake)

# Network modules (HTTP, WebSocket)
include(${CMAKE_CURRENT_LIST_DIR}/../../http/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../websocket/micropython.cmake)

# Game modules
include(${CMAKE_CURRENT_LIST_DIR}/../../ghouls/micropython.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../PicoGTA/micropython.cmake)
