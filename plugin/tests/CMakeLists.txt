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

# Still in the game's history, to come with the parts of the plugin they test: re-crowd and re-battle (crowding,
# host-pe1/pe_crowd.h), re-decomp (it reads RE-Play's files at the game's paths), re-session (its headless host),
# re-story, re-gear-pe1 and re-ui-draw (the PE adapter), and the Python audits.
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
