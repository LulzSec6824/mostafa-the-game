cmake_minimum_required(VERSION 3.22)

project(mostafa-the-game LANGUAGES C)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "This port is Linux-only. Configure on Linux.")
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(MTG_ENABLE_LTO "Enable LTO for Release" ON)
option(MTG_ENABLE_NATIVE "Enable -march=native for Release" ON)
option(MTG_ENABLE_FAST_MATH "Enable -ffast-math for Release" ON)

# Keep local dependency builds focused and deterministic.
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)

set(SDLTTF_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDLTTF_INSTALL OFF CACHE BOOL "" FORCE)

add_subdirectory(SDL)
add_subdirectory(SDL_ttf)

set(MTG_SOURCES
    src/character.c
    src/enemy.c
    src/game.c
    src/graphics.c
    src/player.c
    src/sprite.c
    src/util.c
)

add_executable(mostafa-the-game ${MTG_SOURCES})

target_include_directories(mostafa-the-game PRIVATE src)

target_link_libraries(mostafa-the-game PRIVATE SDL3::SDL3 SDL3_ttf::SDL3_ttf m)

target_compile_options(mostafa-the-game PRIVATE
    $<$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>:-Wall>
    $<$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>:-Wextra>
    $<$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>:-Wpedantic>
    $<$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>:-Wshadow>
    $<$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>:-Wdouble-promotion>
    $<$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>:-Wconversion>
    $<$<CONFIG:Release>:-O3>
    $<$<AND:$<CONFIG:Release>,$<BOOL:${MTG_ENABLE_NATIVE}>>:-march=native>
    $<$<AND:$<CONFIG:Release>,$<BOOL:${MTG_ENABLE_FAST_MATH}>>:-ffast-math>
)

include(CheckIPOSupported)
if(MTG_ENABLE_LTO)
    check_ipo_supported(RESULT mtg_ipo_supported OUTPUT mtg_ipo_output)
    if(mtg_ipo_supported)
        set_property(TARGET mostafa-the-game PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
    else()
        message(WARNING "LTO requested but unavailable: ${mtg_ipo_output}")
    endif()
endif()

add_custom_command(TARGET mostafa-the-game POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/bin
            $<TARGET_FILE_DIR:mostafa-the-game>
    COMMENT "Copying bitmap assets to output directory"
)