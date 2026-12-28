add_library(platform INTERFACE)

target_include_directories(platform INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

if(WIN32)
    add_subdirectory(win32)
    target_link_libraries(platform INTERFACE win_platform)
else()
    add_subdirectory(linux)
    target_link_libraries(platform INTERFACE lin_platform)
endif()
