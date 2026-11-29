cmake_minimum_required(VERSION 3.13)
project(astralis LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(astralis
    src/main.cpp
)

# Make the Wii U portlibs prefix visible to CMake's SDL2 package discovery.
if(DEFINED ENV{DEVKITPRO})
    list(APPEND CMAKE_PREFIX_PATH "$ENV{DEVKITPRO}/portlibs/wiiu")
endif()

# SDL2 is provided by the desktop SDK for PC builds and by wiiu-sdl2 for CafeOS.
find_package(SDL2 REQUIRED)
if(TARGET SDL2::SDL2-static)
    target_link_libraries(astralis PRIVATE SDL2::SDL2-static)
elseif(TARGET SDL2::SDL2)
    target_link_libraries(astralis PRIVATE SDL2::SDL2)
elseif(TARGET SDL2)
    target_link_libraries(astralis PRIVATE SDL2)
else()
    target_include_directories(astralis PRIVATE ${SDL2_INCLUDE_DIRS} ${SDL2_INCLUDE_DIR})
    target_link_libraries(astralis PRIVATE ${SDL2_LIBRARIES})
endif()

if(DEFINED ENV{DEVKITPRO})
    target_include_directories(astralis PRIVATE
        "$ENV{DEVKITPRO}/portlibs/wiiu/include"
        "$ENV{DEVKITPRO}/portlibs/wiiu/include/SDL2"
    )
    target_link_directories(astralis PRIVATE "$ENV{DEVKITPRO}/portlibs/wiiu/lib")
endif()

if(MSVC)
    target_compile_options(astralis PRIVATE /W4)
else()
    target_compile_options(astralis PRIVATE -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)
endif()

# Keep the same relative path for desktop runs; on Wii U the bundle mounts this
# folder at /vol/content/ through wut_create_wuhb(CONTENT ...).
file(COPY "${CMAKE_SOURCE_DIR}/assets" DESTINATION "${CMAKE_BINARY_DIR}")

if(CMAKE_SYSTEM_NAME STREQUAL "CafeOS" OR NINTENDO_WIIU OR WIIU)
    if(NOT COMMAND wut_create_rpx OR NOT COMMAND wut_create_wuhb)
        message(FATAL_ERROR "Wii U toolchain helpers are missing. Configure with powerpc-eabi-cmake from devkitPro.")
    endif()

    wut_create_rpx(astralis)
    wut_create_wuhb(astralis
        NAME "Astralis: Shattered Skies"
        SHORTNAME "Astralis"
        AUTHOR "Astralis Homebrew"
        ICON "${CMAKE_SOURCE_DIR}/assets/meta/icon.png"
        TVSPLASH "${CMAKE_SOURCE_DIR}/assets/meta/tv-splash.png"
        DRCSPLASH "${CMAKE_SOURCE_DIR}/assets/meta/drc-splash.png"
        CONTENT "${CMAKE_SOURCE_DIR}/assets"
    )
endif()
