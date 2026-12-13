# Add the Input C module for PicoDuo.

add_library(usermod_input_pico_duo INTERFACE)

target_sources(usermod_input_pico_duo INTERFACE
    ${CMAKE_CURRENT_LIST_DIR}/input_mp.c
    ${CMAKE_CURRENT_LIST_DIR}/uart_simple.c
)

target_include_directories(usermod_input_pico_duo INTERFACE
    ${CMAKE_CURRENT_LIST_DIR}
    ${CMAKE_CURRENT_LIST_DIR}/..
)

target_link_libraries(usermod INTERFACE usermod_input_pico_duo)
