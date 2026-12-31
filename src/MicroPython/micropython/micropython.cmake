# Add the micropython C module

add_library(usermod_micropython INTERFACE)

target_sources(usermod_micropython INTERFACE
    ${CMAKE_CURRENT_LIST_DIR}/micropython_mp.c
)

target_include_directories(usermod_micropython INTERFACE
    ${CMAKE_CURRENT_LIST_DIR}
)

target_link_libraries(usermod INTERFACE usermod_micropython)
