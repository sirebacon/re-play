# Check the portable code without requiring a compiler, Python, or imported discs.
# Per-host forbidden lists can be supplied with -DHOST_RULES="path1;path2" (each file appends to
# PORTABILITY_ENGINE_HEADERS, PORTABILITY_TOKEN_REGEXES, PORTABILITY_HOST_TEXT_REGEXES and
# PORTABILITY_HOST_IDS). Defaults to PortabilityHostPe1.cmake when present.
cmake_minimum_required(VERSION 3.16)
# -DROOT=<repository> checks another tree (the test of this check).
if(DEFINED ROOT)
    set(mods "${ROOT}")
else()
    set(mods "${CMAKE_CURRENT_LIST_DIR}/../..")
endif()
get_filename_component(mods "${mods}" ABSOLUTE)
# The importer: the copy the add-on and the plugin share (sdk/) and the plugin's own
file(GLOB_RECURSE importer "${mods}/sdk/import/core/*.c" "${mods}/sdk/import/core/*.h" "${mods}/sdk/import/world/*.c"
    "${mods}/sdk/import/world/*.h" "${mods}/plugin/import/*.c" "${mods}/plugin/import/*.h")
# RE-Play's runtime and the enemy rules: the code any host runs. Each host's adapter, like host-pe1/, is apart,
# but the stub host (host-stub/) is checked: it is there to show a host needs nothing of the game.
file(GLOB runtime "${mods}/plugin/runtime/*.c" "${mods}/plugin/runtime/*.h" "${mods}/plugin/enemy/*.c"
    "${mods}/plugin/enemy/*.h" "${mods}/plugin/host-stub/*.c" "${mods}/plugin/host-stub/*.h")
# The game readers: the add-on's (src/pe_src_<game>/)
file(GLOB_RECURSE readers "${mods}/src/pe_src_*/*.c" "${mods}/src/pe_src_*/*.h")
# The contract other code reads about a game being played.
file(GLOB contracts "${mods}/src/play/re_play_api.h" "${mods}/src/play/re_field_audio.h"
    "${mods}/src/play/re_encounter_rooms.h")
# The mod framework's API the add-on and the plugin build against; each host's backend is apart.
file(GLOB framework "${mods}/sdk/host/pe_mod_api.h")

set(all_engine_headers "")
set(all_token_regexes "")
set(rule_group_count 0)

if(DEFINED HOST_RULES AND NOT HOST_RULES STREQUAL "")
    foreach(rule_file IN LISTS HOST_RULES)
        if(NOT EXISTS "${rule_file}")
            message(FATAL_ERROR "Portability host rules file not found: ${rule_file}")
        endif()
        set(PORTABILITY_ENGINE_HEADERS "")
        set(PORTABILITY_TOKEN_REGEXES "")
        set(PORTABILITY_HOST_TEXT_REGEXES "")
        set(PORTABILITY_HOST_IDS "")
        include("${rule_file}")
        list(APPEND all_engine_headers ${PORTABILITY_ENGINE_HEADERS})
        list(APPEND all_token_regexes ${PORTABILITY_TOKEN_REGEXES})
        set(group_text_${rule_group_count} "${PORTABILITY_HOST_TEXT_REGEXES}")
        set(group_ids_${rule_group_count} "${PORTABILITY_HOST_IDS}")
        math(EXPR rule_group_count "${rule_group_count} + 1")
    endforeach()
elseif(EXISTS "${CMAKE_CURRENT_LIST_DIR}/PortabilityHostPe1.cmake")
    set(PORTABILITY_ENGINE_HEADERS "")
    set(PORTABILITY_TOKEN_REGEXES "")
    set(PORTABILITY_HOST_TEXT_REGEXES "")
    set(PORTABILITY_HOST_IDS "")
    include("${CMAKE_CURRENT_LIST_DIR}/PortabilityHostPe1.cmake")
    list(APPEND all_engine_headers ${PORTABILITY_ENGINE_HEADERS})
    list(APPEND all_token_regexes ${PORTABILITY_TOKEN_REGEXES})
    set(group_text_0 "${PORTABILITY_HOST_TEXT_REGEXES}")
    set(group_ids_0 "${PORTABILITY_HOST_IDS}")
    set(rule_group_count 1)
else()
    # Built-in PE1 fallback when CheckRePortability.cmake is copied standalone.
    list(APPEND all_engine_headers
        "pe1/[^
>\"]+"
        "pe_game\\.h"
        "pe_hooks\\.h"
        "pe_imp_pe\\.h"
        "pe_mod_host\\.h"
        "pe_services\\.h"
    )
    list(APPEND all_token_regexes "^(g_|PE_HOOK_)")
    set(group_text_0 "parasite eve|aya brea|(^|[^a-z])aya([^a-z]|$)")
    set(group_ids_0 "pe1")
    set(rule_group_count 1)
endif()

# A host's own mods (PE1's wardrobe, economy...) are never named by shared and guest code: what it needs
# from a host goes through the host's adapter or a service. Their names would go in host_mods.
# This tree holds no host's own mod: the game's own mods are in the game's tree.
set(host_mods "")

# Older CMake (including Android's) can compile at most nine capture groups.
set(literal [=["[^"\\]*(\\.[^"\\]*)*"|'[^'\\]*(\\.[^'\\]*)*']=])
set(block_comment [=[/\*([^*]|\*+[^*/])*\*+/]=])
set(line_comment [=[//[^
]*]=])
set(directive_space "[ 	]|${block_comment}")
set(include "")
if(all_engine_headers)
    string(JOIN "|" engine_headers_joined ${all_engine_headers})
    set(engine_header "([^
>\"]*/)?(${engine_headers_joined})")
    # Nine groups at most in one regex: CMake 3.22 (Android's) refuses a tenth.
    set(include "#(${directive_space})*include(${directive_space})*[<\"]${engine_header}[>\"]")
endif()

set(errors "")
foreach(file IN LISTS importer runtime readers contracts framework)
    file(READ "${file}" code)
    file(RELATIVE_PATH path "${mods}" "${file}")
    string(REGEX MATCH "^src/pe_src_([a-z0-9]+)/" reader "${path}")
    set(reader_game "${CMAKE_MATCH_1}")
    # C splices lines before recognizing tokens. Keep punctuation out of the CMake result list.
    string(REPLACE "\\\n" "" code "${code}")
    string(REGEX REPLACE "[][;]" " " code "${code}")
    # Recognize complete comments and literals before looking for engine tokens inside them.
    if(include)
        string(REGEX MATCHALL "${block_comment}|${line_comment}|${literal}|${include}|[A-Za-z_][A-Za-z_0-9]*" tokens "${code}")
    else()
        string(REGEX MATCHALL "${block_comment}|${line_comment}|${literal}|[A-Za-z_][A-Za-z_0-9]*" tokens "${code}")
    endif()
    # The host game's names belong to its adapter (ReHostGame, the import host): text the player
    # reads in shared code names no host game. A guest reader (pe_src_<game>/) may still name its
    # own game when that game is also listed as a host.
    set(literals "${tokens}")
    list(FILTER literals INCLUDE REGEX "^[\"']")
    foreach(literal_token IN LISTS literals)
        string(TOLOWER "${literal_token}" lower)
        set(host_named FALSE)
        set(gi 0)
        while(gi LESS rule_group_count AND NOT host_named)
            set(g_ids "${group_ids_${gi}}")
            set(g_texts "${group_text_${gi}}")
            set(skip_group FALSE)
            if(reader AND reader_game IN_LIST g_ids)
                set(skip_group TRUE)
            endif()
            if(NOT skip_group)
                foreach(text_rx IN LISTS g_texts)
                    if(lower MATCHES "${text_rx}")
                        set(host_named TRUE)
                        break()
                    endif()
                endforeach()
                if(NOT host_named)
                    foreach(host_id IN LISTS g_ids)
                        string(TOLOWER "\"${host_id}\"" quoted_id)
                        if(lower STREQUAL "${quoted_id}")
                            set(host_named TRUE)
                            break()
                        endif()
                    endforeach()
                endif()
            endif()
            math(EXPR gi "${gi} + 1")
        endwhile()
        if(host_named)
            string(APPEND errors "\n  ${path}: host game named in ${literal_token}")
        endif()
    endforeach()
    set(bad_tokens "")
    foreach(tok IN LISTS tokens)
        if(tok MATCHES "^#")
            list(APPEND bad_tokens "${tok}")
        elseif(NOT tok MATCHES "^(/\\*|//|[\"'])")
            foreach(tok_rx IN LISTS all_token_regexes)
                if(tok MATCHES "${tok_rx}")
                    list(APPEND bad_tokens "${tok}")
                    break()
                endif()
            endforeach()
        endif()
    endforeach()
    list(REMOVE_DUPLICATES bad_tokens)
    foreach(token IN LISTS bad_tokens)
        # Disc reader descriptors and naming tables are portable globals in the source mods.
        if(reader AND token MATCHES "^g_${reader_game}_")
            continue()
        endif()
        string(APPEND errors "\n  ${path}: ${token}")
    endforeach()
endforeach()

if(errors)
    message(FATAL_ERROR "Portable RE code depends on a game engine:${errors}")
endif()
