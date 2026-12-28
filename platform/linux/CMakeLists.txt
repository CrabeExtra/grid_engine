find_package(PkgConfig REQUIRED)
pkg_check_modules(WAYLAND REQUIRED IMPORTED_TARGET wayland-client)
find_package(Vulkan REQUIRED)
# TODO: sort out installing wayland xdg protocols automatically on build instead of including in src.

add_library(lin_platform
    window.cpp
    window_draw.cpp
    window_listeners.cpp
    xdg-shell-protocol.c
    xdg-shell-client-protocol.h
    lin_key_converter.cpp
)

target_link_libraries(lin_platform
    PRIVATE
        PkgConfig::WAYLAND
        Vulkan::Vulkan
    PUBLIC
        app
)

target_include_directories(lin_platform PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
