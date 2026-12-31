# RE-Play as a native plugin for Parasite Eve PC (the game's docs/NATIVE_PLUGINS.md): a library in the
# game's mods folder. It's built against the game's source, for its headers and its import library:
#   cmake -S plugin -B build/plugin -DPE_SOURCE=../parasite-eve-pc && cmake --build build/plugin
cmake_minimum_required(VERSION 3.16)
project(re_play_plugin C)
set(CMAKE_C_STANDARD 11)
# A call to a function with no declaration in sight is a build error: C would take it to return an int and
# cut a pointer it returns to 32 bits, a crash only at run time.
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Werror=implicit-function-declaration)
endif()
set(PE_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/../../parasite-eve-pc" CACHE PATH "the game's source, at the release this is for")
get_filename_component(PE_SOURCE "${PE_SOURCE}" ABSOLUTE)
if(NOT EXISTS "${PE_SOURCE}/mods/host/pe_plugin.h")
    message(FATAL_ERROR "PE_SOURCE (${PE_SOURCE}) has no mods/host/pe_plugin.h: a game with native plugins is needed")
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)

# the game's names, as the kit's fields
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/kit_names.h
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_kit_names.py ${PE_SOURCE} ${CMAKE_CURRENT_BINARY_DIR}/kit_names.h
    DEPENDS tools/gen_kit_names.py ${PE_SOURCE}/mods/host/pe_kit_pe1.c ${PE_SOURCE}/mods/host/pe_kit_pe1.h)
add_custom_target(re-kit-names DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/kit_names.h)

file(GLOB runtime_sources CONFIGURE_DEPENDS runtime/*.c)
file(GLOB import_sources CONFIGURE_DEPENDS import/*.c)   # import code RE-Play needs that the game lacks
file(GLOB adapter_sources CONFIGURE_DEPENDS host-pe1/*.c)
file(GLOB shim_sources CONFIGURE_DEPENDS shim/*.c)
file(GLOB enemy_sources CONFIGURE_DEPENDS enemy/*.c)   # the blow and jump rules: game-neutral data and steps
# RE2's readers, enemy kinds and move hints, as the add-on gives them to the game's importer. The import
# store keeps no extracted files: an asset is decoded from the disc by the reader its catalog entry names,
# so the plugin's own copy of the import library needs them too.
file(GLOB reader_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../src/pe_src_re2/*.c ${CMAKE_CURRENT_SOURCE_DIR}/../src/pe_src_re2/world/*.c)
include(pe_import_sources.cmake OPTIONAL)   # the game's import library files compiled in (pe_import_sources)
# The game's enemy pack builder, for host-pe1/pe_re_enemy_packs.c
set(pack_sources ${PE_SOURCE}/mods/pe_enemy_import/pe_enemy_build.c ${PE_SOURCE}/mods/pe_enemy_import/pe_enemy_pack.c
    ${PE_SOURCE}/mods/pe_enemy_import/pe_enemy_target.c)

# The story packs RE-Play ships (story/<host>/<pack>/*.txt), built in: runtime/pe_re_story_builtin.h
file(GLOB story_builtin_files CONFIGURE_DEPENDS story/*/*/*.txt)
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/pe_re_story_builtin_data.c
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_story_builtin.py ${CMAKE_CURRENT_SOURCE_DIR}/story
            ${CMAKE_CURRENT_BINARY_DIR}/pe_re_story_builtin_data.c
    DEPENDS tools/gen_story_builtin.py ${story_builtin_files})
add_library(re-story-builtin STATIC ${CMAKE_CURRENT_BINARY_DIR}/pe_re_story_builtin_data.c)
target_include_directories(re-story-builtin PRIVATE runtime)
set_target_properties(re-story-builtin PROPERTIES POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden)

add_library(re_play MODULE ${runtime_sources} ${import_sources} ${adapter_sources} ${shim_sources} ${enemy_sources} ${reader_sources} ${pe_import_sources} ${pack_sources}
    ${PE_SOURCE}/third_party/psyz/decomp/src/libgpu/prim.c)   # the GPU packet setters: CPU only, no state
add_dependencies(re_play re-kit-names)
target_link_libraries(re_play PRIVATE re-story-builtin)
set_target_properties(re_play PROPERTIES PREFIX "" OUTPUT_NAME "re_play" C_VISIBILITY_PRESET hidden)
target_include_directories(re_play PRIVATE runtime host-pe1 import compat shim enemy ${CMAKE_CURRENT_SOURCE_DIR}/../src/pe_src_re2 ${CMAKE_CURRENT_BINARY_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/play
    ${PE_SOURCE}/include ${PE_SOURCE}/mods/host ${PE_SOURCE}/mods/pe_enemy_import ${PE_SOURCE}/mods/import/core ${PE_SOURCE}/mods/import/targets/pe1
    ${PE_SOURCE}/third_party/psyz/external/SDL/include ${PE_SOURCE}/third_party/psyz/psyz/include
    ${PE_SOURCE}/third_party/psyz/decomp/include ${PE_SOURCE}/third_party/psyz/external/SDL/src)
target_compile_definitions(re_play PRIVATE __psyz PE_MODS=1 PE_COMBAT_PRESETS=1 PE_RE_PLUGIN=1 PE_IMPORT_WORLD=1 "SDL_DECLSPEC=")
if(NOT MSVC)
    target_compile_options(re_play PRIVATE -fno-strict-aliasing -Wno-unused-parameter)
endif()
set_source_files_properties(${adapter_sources} PROPERTIES COMPILE_OPTIONS "-include;re_kit_pre.h")
if(APPLE)
    # Apple's headers make memcpy and its kind macros (_FORTIFY_SOURCE), which break SDL's function list
    set_source_files_properties(shim/re_sdl.c PROPERTIES COMPILE_OPTIONS "-U_FORTIFY_SOURCE;-D_FORTIFY_SOURCE=0")
    set_target_properties(re_play PROPERTIES SUFFIX ".dylib")   # the game looks for *.dylib
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_definitions(re_play PRIVATE _DEFAULT_SOURCE)   # glibc's names that C11 hides (GCC)
    target_link_options(re_play PRIVATE -Wl,--no-undefined)
    target_link_libraries(re_play PRIVATE m)
endif()
set_source_files_properties(${PE_SOURCE}/third_party/psyz/decomp/src/libgpu/prim.c PROPERTIES
    COMPILE_OPTIONS "-include;string.h")   # psyz's own build gets string.h by its compiler flags

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
