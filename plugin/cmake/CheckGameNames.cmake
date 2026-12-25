# Check that RE-Play's shared code never asks which game it runs by name (T0-22): what a game has, or
# does its own way, is in its game pack (runtime/pe_re_game_pack.h), so a new game is one pack and
# its own files, not a hunt through the shared code. Refused in shared files:
#   1. a game name compared: strcmp(game, "re2"), strncmp("re3", ...)
#   2. a game looked up by name: pe_re_game_named("re2"), pe_re_game_pack("re2")
#   3. a game name picked: cond ? "re2" : NULL
#   4. a game's own code named: pe_re2_room_left(), k_re2_types, PE_RE2_INK_RIBBON (a game's functions,
#      tables and numbers live in its own files and reach shared code through its pack)
#   5. a game's assets named: "re2:player/leon", "re2.handgun" (build the id from the game being played)
#   6. a game named to a call: pe_imp_enemy_kind_asset("re2", ...), pe_re_mount_seat(game, ...) with "re2"
# Allowed: a game's own files (named *_reN.c, *_dcN_*.h and the like, or reN_*.c / pe_reN_*.h), tables
# that list games ({"re2", ...}, .game = "re2"), since those are where a game says what it is, the
# script format's numbers (PE_RE2_OP_*, PE_RE2_MEMBER_* and the like: the room format RE-Play reads, not
# a game's rules), and the few places listed in k_allowed below, each with its reason.
# Runs without a compiler, like CheckRawReads.cmake. -DROOT=<plugin folder> checks another tree.
cmake_minimum_required(VERSION 3.16)
if(DEFINED ROOT)
    set(mods "${ROOT}")
else()
    set(mods "${CMAKE_CURRENT_LIST_DIR}/..")
endif()
get_filename_component(mods "${mods}" ABSOLUTE)
# The shared code: the runtime, the PE1 host and the enemy rules. Each game's own files sit beside it.
file(GLOB_RECURSE shared "${mods}/runtime/*.c" "${mods}/runtime/*.h" "${mods}/host-pe1/*.c" "${mods}/host-pe1/*.h"
    "${mods}/enemy/*.c" "${mods}/enemy/*.h")

set(literal [=["[^"\\]*(\\.[^"\\]*)*"]=])
set(block_comment [=[/\*([^*]|\*+[^*/])*\*+/]=])
set(line_comment [=[//[^
]*]=])
set(sp "[ 	\n]*")
set(name [=["re[0-9]+"]=])
set(compared "strn?cmp${sp}\\(([^@\"(){}]|${literal})*${name}")
set(looked_up "pe_re_game_(named|pack)${sp}\\(${sp}${name}")
set(picked "\\?${sp}${name}")
set(argument "[A-Za-z0-9_]${sp}\\(${sp}${name}${sp}[,)]|,${sp}${name}${sp}[,)]")
set(own_code "[A-Za-z0-9_]*(pe_re|PE_RE|k_re)[0-9]+(_[A-Za-z0-9_]*)?")
set(own_code_named "^(pe_re|PE_RE|k_re)[0-9]+")
set(format_number "^PE_RE[0-9]+_(OP|MEMBER|CMP|FLOOR|CALC|WORK|PARTS|FLAG)(_|$)")
set(asset_name [=[^"re[0-9]+[:.]]=])

# Shared files that still name one game's code: path within the plugin folder @@ what it may name @@
# why. Keep this short: each line is a place a new game can't reach without editing shared code.
set(k_allowed
    "runtime/pe_re_sce.c@@^pe_re2_decomp_@@RE2's own command functions behind the script adapter"
    "runtime/pe_re_scd.h@@^pe_re2_decomp@@the script runner's RE2 command table"
    "runtime/pe_re_scd.c@@^pe_re2_(ivy|shape_g[14]_[a-z]+|blast_[a-z_]+|burst_push)$@@RE2's enemy routines in the script runner"
    "runtime/pe_re_config.c@@^(k_re2_cnf_|pe_re2_config)@@RE2's option screen"
    "runtime/pe_re_map.c@@^(pe_re2_room_left|\"re2:maps/)@@RE2's map screen"
    "host-pe1/pe_re_stage.c@@^(pe_re2_ivy|pe_re2_proximity_enemy)$@@RE2's enemy drawing in the PE1 host"
    "host-pe1/pe_re_stage.c@@^\"re2:(%s)?\"$@@RE2's save screen, shown only for RE2's rooms"
    "host-pe1/pe_re_card_saves.c@@^pe_re2_room_name$@@RE2's save screen: the rooms it names on PE's cards"
    "host-pe1/pe_re_enemy_rules.c@@.@@RE2's enemy routines on PE's battles, by RE2's kinds (enemy routines stay RE2's, and another game brings its own beside it)")

set(errors "")
foreach(file IN LISTS shared)
    get_filename_component(base "${file}" NAME)
    if(base MATCHES "_[a-z][a-z][a-z]?[0-9]+(_[A-Za-z0-9_]*)?\\.[ch]$" OR base MATCHES "^(pe_)?re[0-9]+_.*\\.[ch]$")
        continue()
    endif()
    file(READ "${file}" code)
    file(RELATIVE_PATH path "${mods}" "${file}")
    string(REPLACE "\\\n" "" code "${code}")
    string(REPLACE ";" "@" flat "${code}")
    string(REGEX REPLACE "[][]" " " flat "${flat}")
    string(REGEX MATCHALL "${block_comment}|${line_comment}|${compared}|${looked_up}|${picked}|${argument}|${literal}|${own_code}" tokens "${flat}")
    foreach(tok IN LISTS tokens)
        if(tok MATCHES "^(/\\*|//)")
            continue()
        endif()
        set(why "ask the game's pack (pe_re_game_pack.h) what the game has")
        if(tok MATCHES "^\"")
            if(NOT tok MATCHES "${asset_name}")
                continue()
            endif()
            set(why "build the asset's id from the game being played")
        elseif(tok MATCHES "^[A-Za-z0-9_]+$")
            if(NOT tok MATCHES "${own_code_named}" OR tok MATCHES "${format_number}")
                continue()
            endif()
            set(why "move it to the game's own files and reach it through its pack")
        endif()
        set(allowed 0)
        foreach(entry IN LISTS k_allowed)
            string(REPLACE "@@" ";" parts "${entry}")
            list(GET parts 0 where)
            list(GET parts 1 what)
            if(path STREQUAL where AND tok MATCHES "${what}")
                set(allowed 1)
            endif()
        endforeach()
        if(allowed)
            continue()
        endif()
        string(REGEX REPLACE "[ 	\n]+" " " shown "${tok}")
        string(APPEND errors "\n  ${path}: ${shown}: ${why}")
    endforeach()
endforeach()

if(errors)
    message(FATAL_ERROR "Shared RE-Play code asks which game it is by name:${errors}")
endif()
