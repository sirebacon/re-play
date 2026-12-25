# Run the build's checker against an isolated tree with known good and bad sources.
cmake_minimum_required(VERSION 3.16)
set(fixture "${CMAKE_CURRENT_BINARY_DIR}/re-portability-guard-fixture")
file(REMOVE_RECURSE "${fixture}")
file(MAKE_DIRECTORY "${fixture}/cmake" "${fixture}/plugin/runtime" "${fixture}/plugin/host-pe1" "${fixture}/plugin/enemy"
    "${fixture}/sdk/import/core" "${fixture}/src/pe_src_re2" "${fixture}/src/pe_src_ff7" "${fixture}/src/play")
configure_file("${guard}" "${fixture}/cmake/CheckRePortability.cmake" COPYONLY)
set(check "${CMAKE_COMMAND}" -DROOT=${fixture} -P "${fixture}/cmake/CheckRePortability.cmake")

file(WRITE "${fixture}/plugin/runtime/fixture.c" [=[
/* #include "pe1/in_comment.h"; g_Comment */
const char *example = "escaped quote: \" #include <pe1/in_string.h> g_String";
#include "pe_mod_api.h"
]=])
# the PE1 host's adapter may use the game's engine: it isn't scanned
file(WRITE "${fixture}/plugin/host-pe1/fixture.c" "#include <pe1/game_state.h>\nint g_PlayerEntity;\n")
file(WRITE "${fixture}/plugin/enemy/fixture.c" "int ok;\n")
file(WRITE "${fixture}/src/pe_src_re2/fixture.c" "int g_re2_reader;\n")
file(WRITE "${fixture}/src/pe_src_ff7/fixture.c" "#include \"pe_mod_api.h\"\nint g_ff7_reader;\n")
file(WRITE "${fixture}/sdk/import/core/fixture.h" "#include <stdint.h>\n")
file(WRITE "${fixture}/src/play/re_play_api.h" "#include <stdint.h>\n")

execute_process(COMMAND ${check} RESULT_VARIABLE result ERROR_VARIABLE diagnostic)
if(NOT result STREQUAL "0")
    message(FATAL_ERROR "Guard rejected portable code or scanned the adapter:\n${diagnostic}")
endif()

file(APPEND "${fixture}/plugin/runtime/fixture.c" [=[
# /* comment before directive */ include /* comment before path */ "../pe1/game_state.h"
# include <pe_game.h>
# inc\
lude "pe_hooks.h"
int fixture(void) { return g_PlayerEntity + PE_HOOK_FRAME; }
]=])
file(APPEND "${fixture}/sdk/import/core/fixture.h" "extern int g_ImporterEngineGlobal;\n")
file(APPEND "${fixture}/src/pe_src_re2/fixture.c" "extern int g_ReaderEngineGlobal;\n")
file(APPEND "${fixture}/src/pe_src_ff7/fixture.c" "#include \"pe_mod_host.h\"\n")
file(APPEND "${fixture}/plugin/enemy/fixture.c" "#include \"pe_imp_pe.h\"\nextern int g_EnemyEngineGlobal;\n")
file(APPEND "${fixture}/src/play/re_play_api.h" "#include \"pe1/battle_runtime.h\"\n")
file(APPEND "${fixture}/plugin/runtime/fixture.c" [=[
const char *back = "Back to Parasite Eve";
const char *who = "Aya walks in";
const char *host_id = "pe1";
]=])

execute_process(COMMAND ${check} RESULT_VARIABLE result ERROR_VARIABLE diagnostic)
if(result STREQUAL "0")
    message(FATAL_ERROR "Guard accepted engine dependencies")
endif()
foreach(expected IN ITEMS pe1/game_state.h pe_game.h pe_hooks.h g_PlayerEntity PE_HOOK_FRAME
        g_ImporterEngineGlobal g_ReaderEngineGlobal pe_imp_pe.h g_EnemyEngineGlobal pe1/battle_runtime.h
        "src/pe_src_ff7/fixture.c: #include \"pe_mod_host.h\""
        "Back to Parasite Eve" "Aya walks in" "pe1")
    string(FIND "${diagnostic}" "${expected}" found)
    if(found EQUAL -1)
        message(FATAL_ERROR "Guard missed ${expected}:\n${diagnostic}")
    endif()
endforeach()
string(FIND "${diagnostic}" "host-pe1" found)
if(NOT found EQUAL -1)
    message(FATAL_ERROR "Guard scanned the PE1 host's adapter:\n${diagnostic}")
endif()

# A second host supplies its own forbidden list via -DHOST_RULES without editing CheckRePortability.cmake.
set(fixture2 "${CMAKE_CURRENT_BINARY_DIR}/re-portability-second-host-fixture")
file(REMOVE_RECURSE "${fixture2}")
file(MAKE_DIRECTORY "${fixture2}/cmake" "${fixture2}/sdk/import/core" "${fixture2}/plugin/host-re2pc"
    "${fixture2}/src/pe_src_re2")
configure_file("${guard}" "${fixture2}/cmake/CheckRePortability.cmake" COPYONLY)
set(check2 "${CMAKE_COMMAND}" -DROOT=${fixture2})
set(host2_rules "${fixture2}/cmake/PortabilityHostRe2Pc.cmake")
file(WRITE "${host2_rules}" [=[
list(APPEND PORTABILITY_ENGINE_HEADERS
    "re2pc/[^\n>\"]+"
    "bio2_engine\\.h"
)
list(APPEND PORTABILITY_TOKEN_REGEXES "^(g_bio2_|R2_HOOK_)")
list(APPEND PORTABILITY_HOST_TEXT_REGEXES "bio2 host|raccoon host|resident evil 2")
list(APPEND PORTABILITY_HOST_IDS "re2pc" "re2")
]=])
file(WRITE "${fixture2}/sdk/import/core/clean.c" "#include <stdint.h>\nint ok(void) { return 0; }\n")
# A guest reader for re2 is allowed to name its own guest game even when re2 is listed as a host.
file(WRITE "${fixture2}/src/pe_src_re2/reader.c"
    "const char *game_id = \"re2\";\nconst char *game_name = \"Resident Evil 2\";\n")
file(WRITE "${fixture2}/plugin/host-re2pc/adapter.c"
    "#include \"re2pc/engine.h\"\nint g_bio2_state = R2_HOOK_FRAME;\n")

execute_process(COMMAND ${check2} "-DHOST_RULES=${host2_rules}" -P "${fixture2}/cmake/CheckRePortability.cmake"
    RESULT_VARIABLE result2 ERROR_VARIABLE diagnostic2)
if(NOT result2 STREQUAL "0")
    message(FATAL_ERROR "Second-host guard rejected clean code, its guest reader, or scanned its adapter:\n${diagnostic2}")
endif()

file(APPEND "${fixture2}/sdk/import/core/clean.c" [=[
#include "re2pc/camera.h"
#include "bio2_engine.h"
const char *label = "Back to Bio2 Host";
const char *hid = "re2pc";
int leak(void) { return g_bio2_room + R2_HOOK_UPDATE; }
]=])

execute_process(COMMAND ${check2} "-DHOST_RULES=${host2_rules}" -P "${fixture2}/cmake/CheckRePortability.cmake"
    RESULT_VARIABLE result2 ERROR_VARIABLE diagnostic2)
if(result2 STREQUAL "0")
    message(FATAL_ERROR "Second-host guard accepted second-host engine dependencies")
endif()
foreach(expected IN ITEMS re2pc/camera.h bio2_engine.h g_bio2_room R2_HOOK_UPDATE "Back to Bio2 Host" "re2pc")
    string(FIND "${diagnostic2}" "${expected}" found)
    if(found EQUAL -1)
        message(FATAL_ERROR "Second-host guard missed ${expected}:\n${diagnostic2}")
    endif()
endforeach()

# Multiple host rule files can be enforced together in one pass: pe_src_re2 still rejects PE1 names
# and RE2 engine headers even though it may name its own guest game.
get_filename_component(guard_dir "${guard}" DIRECTORY)
set(pe1_rules "${guard_dir}/PortabilityHostPe1.cmake")
file(APPEND "${fixture2}/sdk/import/core/clean.c" "\n#include \"pe_game.h\"\n")
file(APPEND "${fixture2}/src/pe_src_re2/reader.c"
    "\n#include \"re2pc/camera.h\"\nconst char *other = \"Parasite Eve\";\n")
execute_process(COMMAND ${check2} "-DHOST_RULES=${pe1_rules};${host2_rules}" -P "${fixture2}/cmake/CheckRePortability.cmake"
    RESULT_VARIABLE result_both ERROR_VARIABLE diagnostic_both)
if(result_both STREQUAL "0")
    message(FATAL_ERROR "Combined guard accepted mixed host dependencies")
endif()
foreach(expected IN ITEMS pe_game.h bio2_engine.h g_bio2_room
        "src/pe_src_re2/reader.c: #include \"re2pc/camera.h\""
        "src/pe_src_re2/reader.c: host game named in \"Parasite Eve\"")
    string(FIND "${diagnostic_both}" "${expected}" found)
    if(found EQUAL -1)
        message(FATAL_ERROR "Combined guard missed ${expected}:\n${diagnostic_both}")
    endif()
endforeach()
