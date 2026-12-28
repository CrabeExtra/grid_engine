
add_library(win_platform
    window.cpp
    window_draw.cpp
)

target_link_libraries(win_platform
    PRIVATE
        d2d1
        dxgi
        dwrite
    PUBLIC
        app
)

target_include_directories(win_platform PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)