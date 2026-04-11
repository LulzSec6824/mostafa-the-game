cmake_minimum_required(VERSION 3.22)

project(mostafa-the-game LANGUAGES C)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "This port is Linux-only. Configure on Linux.")
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(MTG_ENABLE_LTO "Enable LTO for Release" ON)
option(MTG_ENABLE_NATIVE "Enable -march=native for Release" OFF)
option(MTG_ENABLE_FAST_MATH "Enable -ffast-math for Release" OFF)
set(MTG_OPT_PROFILE "portable" CACHE STRING "Release optimization profile: portable or max-native")
set_property(CACHE MTG_OPT_PROFILE PROPERTY STRINGS portable max-native)

string(TOLOWER "${MTG_OPT_PROFILE}" MTG_OPT_PROFILE_NORMALIZED)
if(NOT MTG_OPT_PROFILE_NORMALIZED STREQUAL "portable" AND NOT MTG_OPT_PROFILE_NORMALIZED STREQUAL "max-native")
    message(FATAL_ERROR "MTG_OPT_PROFILE must be one of: portable, max-native")
endif()

set(MTG_RELEASE_ENABLE_NATIVE "${MTG_ENABLE_NATIVE}")
set(MTG_RELEASE_ENABLE_FAST_MATH "${MTG_ENABLE_FAST_MATH}")

if(MTG_OPT_PROFILE_NORMALIZED STREQUAL "max-native")
    set(MTG_RELEASE_ENABLE_NATIVE ON)
    set(MTG_RELEASE_ENABLE_FAST_MATH ON)
endif()

message(STATUS
    "MTG release profile=${MTG_OPT_PROFILE_NORMALIZED} "
    "(LTO=${MTG_ENABLE_LTO}, native=${MTG_RELEASE_ENABLE_NATIVE}, fast-math=${MTG_RELEASE_ENABLE_FAST_MATH})"
)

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
    $<$<AND:$<CONFIG:Release>,$<OR:$<C_COMPILER_ID:GNU>,$<C_COMPILER_ID:Clang>>>:-fomit-frame-pointer>
    $<$<AND:$<CONFIG:Release>,$<OR:$<C_COMPILER_ID:GNU>,$<C_COMPILER_ID:Clang>>>:-ffunction-sections>
    $<$<AND:$<CONFIG:Release>,$<OR:$<C_COMPILER_ID:GNU>,$<C_COMPILER_ID:Clang>>>:-fdata-sections>
    $<$<AND:$<CONFIG:Release>,$<BOOL:${MTG_RELEASE_ENABLE_NATIVE}>>:-march=native>
    $<$<AND:$<CONFIG:Release>,$<BOOL:${MTG_RELEASE_ENABLE_FAST_MATH}>>:-ffast-math>
)

target_link_options(mostafa-the-game PRIVATE
    $<$<AND:$<CONFIG:Release>,$<OR:$<C_COMPILER_ID:GNU>,$<C_COMPILER_ID:Clang>>>:-Wl,--gc-sections>
    $<$<AND:$<CONFIG:Release>,$<OR:$<C_COMPILER_ID:GNU>,$<C_COMPILER_ID:Clang>>>:-Wl,-O1>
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