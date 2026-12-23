# RE-Play's own tests, brought over from the game's repository (where they ran until the handoff, 6e3a0896a).
# They build RE-Play's runtime and the game's import library without the game, so they run on any machine.
add_library(re-play-core STATIC ${runtime_sources} ${import_sources} ${enemy_sources} ${pe_import_sources})
target_include_directories(re-play-core PUBLIC ../runtime ../import ../compat ../enemy ../tests
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/play
    ${PE_SOURCE}/include ${PE_SOURCE}/mods/host ${PE_SOURCE}/mods/pe_enemy_import ${PE_SOURCE}/mods/import/core
    ${PE_SOURCE}/mods/import/world ${PE_SOURCE}/mods/import/targets/pe1
    ${PE_SOURCE}/third_party/psyz/external/SDL/include ${PE_SOURCE}/third_party/psyz/psyz/include
    ${PE_SOURCE}/third_party/psyz/decomp/include)
target_compile_definitions(re-play-core PUBLIC __psyz "SDL_DECLSPEC=" PE_MODS=1 PE_COMBAT_PRESETS=1 PE_IMPORT_WORLD=1)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_definitions(re-play-core PUBLIC _DEFAULT_SOURCE)
endif()
if(NOT MSVC)
    target_compile_options(re-play-core PRIVATE -fno-strict-aliasing -Wno-unused-parameter)
    target_link_libraries(re-play-core PUBLIC m)
endif()

# Still in the game's history: the Python audits and the captures of the running game.
foreach(name re_depth re_card re_config re_esp mod_re_inv re_save re_audio mod_re_menu)
    string(REPLACE "_" "-" test_name ${name})
    string(REGEX REPLACE "^mod-" "" test_name ${test_name})
    add_executable(test-${test_name} pe_${name}_test.c)
    target_link_libraries(test-${test_name} PRIVATE re-play-core)
    target_compile_options(test-${test_name} PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
    add_test(NAME ${test_name} COMMAND test-${test_name})
endforeach()
target_sources(test-re-audio PRIVATE re_host_none.c)
target_include_directories(test-re-depth PRIVATE ../host-pe1)

# Failing already at the handoff, with the same code and tests; CI leaves them out with -LE known-failing until
# they're fixed. re-card: the test wants 'A' (0x1D) drawn {1, 0x0D}, the table has {0, 0x0E}; one of them is off
# from RE2's msg_space. re-audio: the sound audit wants pe_imp_spu_decode to stop at a sound's loop end, which
# RE-Play's old branch of the game did and the game's import library doesn't yet.
set_tests_properties(re-card re-audio PROPERTIES LABELS known-failing)

# SDL from the game's checkout, for its files, threads and strings only.
foreach(part AUDIO VIDEO GPU RENDER CAMERA JOYSTICK HAPTIC HIDAPI POWER SENSOR DIALOG TRAY)
    set(SDL_${part} OFF CACHE BOOL "" FORCE)
endforeach()
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_UNIX_CONSOLE_BUILD ON CACHE BOOL "" FORCE)
add_subdirectory(${PE_SOURCE}/third_party/psyz/external/SDL ${CMAKE_CURRENT_BINARY_DIR}/sdl EXCLUDE_FROM_ALL)

# Battles, crowding against real collision, and Aya's gear.
foreach(name mod_re_battle re_crowd re_gear_pe1 re_story)
    string(REPLACE "_" "-" test_name ${name})
    string(REGEX REPLACE "^mod-" "" test_name ${test_name})
    add_executable(test-${test_name} pe_${name}_test.c)
    target_link_libraries(test-${test_name} PRIVATE re-play-core)
    target_include_directories(test-${test_name} PRIVATE ../host-pe1)
    target_compile_options(test-${test_name} PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
    add_test(NAME ${test_name} COMMAND test-${test_name})
endforeach()
target_sources(test-re-gear-pe1 PRIVATE ../host-pe1/pe_re_gear.c ../host-pe1/pe_re_gear_re2.c)
target_sources(test-re-story PRIVATE ../host-pe1/pe_re_story_files.c)
target_link_libraries(test-re-story PRIVATE SDL3::SDL3-static)
target_compile_definitions(test-re-story PRIVATE
    PE_RE_STORY_EXAMPLE="${CMAKE_CURRENT_SOURCE_DIR}/../docs/re_story_example/barry_at_kendos/pack.txt"
    PE_RE_STORY_GUIDE="${CMAKE_CURRENT_SOURCE_DIR}/../docs/RE_STORY_GUIDE.md")

# RE-Play's script tables against the RE2 decompilation's (runtime/pe_re2_decomp.h): it reads the sources.
add_executable(test-re2-decomp pe_re2_decomp_test.c)
target_include_directories(test-re2-decomp PRIVATE ../runtime)
target_compile_definitions(test-re2-decomp PRIVATE PE_SOURCE_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/..")
add_test(NAME re2-decomp COMMAND test-re2-decomp "${CMAKE_CURRENT_SOURCE_DIR}/..")

# The whole runtime on a second, headless host. re-session: rooms, doors, items, saves, movies and scenes on
# made-up data. re-route: a scripted run of a game's story as a player would do it. PE_TEST_RE2_DISC names a
# Resident Evil 2 disc image: re-session then checks its rooms too, and without one re-route is skipped.
set(headless_sources pe_re_headless_host.c re_adapter_none.c ../host-pe1/pe_re_play_mod.c
    ../host-pe1/pe_re_story_files.c ../host-pe1/pe_trip_result.c ${reader_sources})
add_executable(test-re-session pe_mod_re_session_test.c ${headless_sources})
add_executable(test-re-route pe_re_route_test.c pe_re_route_re2.c pe_re_route_cover.c pe_re_route_heap.c
    pe_re_route_trace.c pe_frame_cost.c ${headless_sources})
foreach(name re-session re-route)
    target_link_libraries(test-${name} PRIVATE re-play-core SDL3::SDL3-static)
    target_include_directories(test-${name} PRIVATE ../host-pe1 ../../src/pe_src_re2)
    target_compile_definitions(test-${name} PRIVATE PE_INTERFACE_TEXT_FALLBACK=1)
    target_compile_options(test-${name} PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
    add_test(NAME ${name} COMMAND test-${name})
endforeach()
set_tests_properties(re-session PROPERTIES TIMEOUT 600)
set_tests_properties(re-route PROPERTIES TIMEOUT 900 SKIP_RETURN_CODE 77)   # 77: no disc set

# RE2's menus drawn into a picture, no window; PE_TEST_RE2_DISC adds the disc's own item icons.
if(EXISTS ${PE_SOURCE}/mods/host/ui/pe_ui_raster.c)
    add_executable(test-re-ui-draw pe_re_ui_draw_test.c ../host-pe1/pe_re_ui_draw.c ../shim/re_ui_image.c
        ${PE_SOURCE}/mods/host/ui/pe_ui_raster.c ../../src/pe_src_re2/world/pe_src_re2_items.c
        ../../src/pe_src_re2/world/pe_src_re2_files.c ../../src/pe_src_re2/world/pe_src_re2_exe.c)
    target_link_libraries(test-re-ui-draw PRIVATE re-play-core SDL3::SDL3-static)
    target_include_directories(test-re-ui-draw PRIVATE ../host-pe1 ../../src/pe_src_re2 ${PE_SOURCE}/src/main)
    target_compile_definitions(test-re-ui-draw PRIVATE PE_INTERFACE_TEXT_FALLBACK=1
        PE_RE_STORY_EXAMPLE="${CMAKE_CURRENT_SOURCE_DIR}/../docs/re_story_example/barry_at_kendos/pack.txt")
    target_compile_options(test-re-ui-draw PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
    add_test(NAME re-ui-draw COMMAND test-re-ui-draw)
endif()
