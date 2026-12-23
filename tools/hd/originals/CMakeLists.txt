# Writes a game's original pictures, from the player's own disc, for tools/hd to match an HD pack against.
#   cmake -S tools/hd/originals -B build/hd-originals -DPE_SOURCE=../pe-kit && cmake --build build/hd-originals
cmake_minimum_required(VERSION 3.16)
project(re_hd_originals C)
set(CMAKE_C_STANDARD 11)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(PE_SOURCE "" CACHE PATH "the game's source with the kit (plugin/tools/pe_kit_checkout.sh)")
get_filename_component(PE_SOURCE "${PE_SOURCE}" ABSOLUTE)
get_filename_component(REPO "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
if(NOT EXISTS "${PE_SOURCE}/mods/import/core/pe_imp.h")
    message(FATAL_ERROR "PE_SOURCE (${PE_SOURCE}) isn't the game's source")
endif()
include(${REPO}/plugin/pe_import_sources.cmake)
file(GLOB import_sources CONFIGURE_DEPENDS ${REPO}/plugin/import/*.c)
file(GLOB reader_sources CONFIGURE_DEPENDS ${REPO}/src/pe_src_re2/*.c ${REPO}/src/pe_src_re2/world/*.c)
file(GLOB exporters CONFIGURE_DEPENDS export_*.c)

foreach(part AUDIO VIDEO GPU RENDER CAMERA JOYSTICK HAPTIC HIDAPI POWER SENSOR DIALOG TRAY)
    set(SDL_${part} OFF CACHE BOOL "" FORCE)
endforeach()
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_UNIX_CONSOLE_BUILD ON CACHE BOOL "" FORCE)
add_subdirectory(${PE_SOURCE}/third_party/psyz/external/SDL sdl EXCLUDE_FROM_ALL)

add_executable(re-hd-originals main.c ${exporters} ${import_sources} ${reader_sources} ${pe_import_sources}
    ${PE_SOURCE}/src/overlays/mdec_diag/vlc_build.c)
target_include_directories(re-hd-originals PRIVATE . ../names ${REPO}/plugin/import ${REPO}/plugin/compat ${REPO}/plugin/runtime
    ${REPO}/src/pe_src_re2 ${REPO}/src/play ${PE_SOURCE}/include ${PE_SOURCE}/mods/host ${PE_SOURCE}/mods/import/core
    ${PE_SOURCE}/mods/import/world ${PE_SOURCE}/mods/import/targets/pe1
    ${PE_SOURCE}/third_party/psyz/external/SDL/include ${PE_SOURCE}/third_party/psyz/psyz/include
    ${PE_SOURCE}/third_party/psyz/decomp/include)
target_compile_definitions(re-hd-originals PRIVATE __psyz "SDL_DECLSPEC=" PE_MODS=1 PE_IMPORT_WORLD=1)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_definitions(re-hd-originals PRIVATE _DEFAULT_SOURCE)
endif()
target_link_libraries(re-hd-originals PRIVATE SDL3::SDL3-static)
if(NOT MSVC)
    target_link_libraries(re-hd-originals PRIVATE m)
endif()
