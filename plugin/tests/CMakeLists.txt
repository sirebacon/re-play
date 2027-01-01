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

# Still in the game's history: the captures of the running game. The sims and audits are at the end.
foreach(name re_depth re_card re_clock re_run re_plus re_results re_rewards re_config re_esp re_ride mod_re_inv re_save re_audio mod_re_menu re_walls re_solid re_partner_climb re_gun_light)
    string(REPLACE "_" "-" test_name ${name})
    string(REGEX REPLACE "^mod-" "" test_name ${test_name})
    add_executable(test-${test_name} pe_${name}_test.c)
    target_link_libraries(test-${test_name} PRIVATE re-play-core)
    target_compile_options(test-${test_name} PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
    add_test(NAME ${test_name} COMMAND test-${test_name})
endforeach()
target_sources(test-re-audio PRIVATE re_host_none.c)
target_sources(test-re-clock PRIVATE re_host_none.c)
target_sources(test-re-run PRIVATE re_host_none.c)
target_sources(test-re-gun-light PRIVATE re_host_none.c)
target_sources(test-re-results PRIVATE re_host_none.c)
target_sources(test-re-rewards PRIVATE re_host_none.c)
target_sources(test-re-solid PRIVATE re_host_none.c)
target_sources(test-re-partner-climb PRIVATE re_host_none.c)
target_include_directories(test-re-depth PRIVATE ../host-pe1)

# An enemy's scenes (a game-neutral list of stages), RE2's G last form's on them.
add_executable(test-enemy-stage pe_enemy_stage_test.c)
target_link_libraries(test-enemy-stage PRIVATE re-play-core)
target_compile_options(test-enemy-stage PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-stage COMMAND test-enemy-stage)

# RE2's G in its second and third forms.
add_executable(test-enemy-g23 pe_enemy_g23_test.c)
target_link_libraries(test-enemy-g23 PRIVATE re-play-core)
target_compile_options(test-enemy-g23 PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-g23 COMMAND test-enemy-g23)

# Shared elemental reactions (fire, acid, electricity) and lost body parts.
add_executable(test-enemy-damage pe_enemy_damage_test.c)
target_link_libraries(test-enemy-damage PRIVATE re-play-core)
target_compile_options(test-enemy-damage PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-damage COMMAND test-enemy-damage)

# A zombie's arms, shot or torn off, and how a loose one falls.
add_executable(test-enemy-limbs pe_enemy_limbs_re2_test.c)
target_link_libraries(test-enemy-limbs PRIVATE re-play-core)
target_compile_options(test-enemy-limbs PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-limbs COMMAND test-enemy-limbs)
add_executable(test-enemy-hits pe_enemy_hits_test.c)
target_link_libraries(test-enemy-hits PRIVATE re-play-core)
target_compile_options(test-enemy-hits PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-hits COMMAND test-enemy-hits)

# How RE2's zombies die.
add_executable(test-enemy-death pe_enemy_death_re2_test.c)
target_link_libraries(test-enemy-death PRIVATE re-play-core)
target_compile_options(test-enemy-death PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-death COMMAND test-enemy-death)

# A zombie's torn parts, off its own model.
add_executable(test-enemy-stump pe_enemy_stump_re2_test.c ${PE_SOURCE}/mods/pe_enemy_import/pe_enemy_build.c
    ${PE_SOURCE}/mods/pe_enemy_import/pe_enemy_pack.c)
target_link_libraries(test-enemy-stump PRIVATE re-play-core)
target_compile_options(test-enemy-stump PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-stump COMMAND test-enemy-stump)

# RE2's zombie cut in half.
add_executable(test-enemy-halves pe_enemy_halves_re2_test.c)
target_link_libraries(test-enemy-halves PRIVATE re-play-core)
target_compile_options(test-enemy-halves PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-halves COMMAND test-enemy-halves)

# RE2's fire and acid on its zombies, giant spider and moth.
add_executable(test-enemy-burn pe_enemy_burn_re2_test.c)
target_link_libraries(test-enemy-burn PRIVATE re-play-core)
target_compile_options(test-enemy-burn PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-burn COMMAND test-enemy-burn)

# A standing zombie's sway, reel and fall, and the plant's flower.
add_executable(test-enemy-flinch pe_enemy_flinch_test.c)
target_link_libraries(test-enemy-flinch PRIVATE re-play-core)
target_compile_options(test-enemy-flinch PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-flinch COMMAND test-enemy-flinch)
add_executable(test-enemy-pair pe_enemy_pair_test.c)
target_link_libraries(test-enemy-pair PRIVATE re-play-core)
target_compile_options(test-enemy-pair PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-pair COMMAND test-enemy-pair)
# People whose parts turn into twins (Marvin in 2-02).
add_executable(test-re-twins pe_re_twins_test.c)
target_link_libraries(test-re-twins PRIVATE re-play-core)
target_compile_options(test-re-twins PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME re-twins COMMAND test-re-twins)
add_executable(test-enemy-young-scene pe_enemy_young_scene_test.c re_host_none.c)
target_link_libraries(test-enemy-young-scene PRIVATE re-play-core)
target_compile_options(test-enemy-young-scene PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-young-scene COMMAND test-enemy-young-scene)
add_executable(test-repaint pe_re_repaint_test.c re_host_none.c)
target_link_libraries(test-repaint PRIVATE re-play-core)
target_compile_options(test-repaint PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME re-repaint COMMAND test-repaint)
add_executable(test-enemy-young-death pe_enemy_young_death_test.c)
target_link_libraries(test-enemy-young-death PRIVATE re-play-core)
target_compile_options(test-enemy-young-death PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-young-death COMMAND test-enemy-young-death)
add_executable(test-enemy-young-walk pe_enemy_young_walk_test.c)
target_link_libraries(test-enemy-young-walk PRIVATE re-play-core)
target_compile_options(test-enemy-young-walk PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-young-walk COMMAND test-enemy-young-walk)
add_executable(test-enemy-young-birth pe_enemy_young_birth_test.c)
target_link_libraries(test-enemy-young-birth PRIVATE re-play-core)
target_compile_options(test-enemy-young-birth PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-young-birth COMMAND test-enemy-young-birth)
add_executable(test-enemy-dog-death pe_enemy_dog_death_test.c)
target_link_libraries(test-enemy-dog-death PRIVATE re-play-core)
target_compile_options(test-enemy-dog-death PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-dog-death COMMAND test-enemy-dog-death)
add_executable(test-enemy-dog-init pe_enemy_dog_init_test.c)
target_link_libraries(test-enemy-dog-init PRIVATE re-play-core)
target_compile_options(test-enemy-dog-init PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-dog-init COMMAND test-enemy-dog-init)
add_executable(test-enemy-dog-sleep pe_enemy_dog_sleep_test.c)
target_link_libraries(test-enemy-dog-sleep PRIVATE re-play-core)
target_compile_options(test-enemy-dog-sleep PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-dog-sleep COMMAND test-enemy-dog-sleep)
add_executable(test-enemy-mr-x-flame pe_enemy_mr_x_flame_test.c)
target_link_libraries(test-enemy-mr-x-flame PRIVATE re-play-core)
target_compile_options(test-enemy-mr-x-flame PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-mr-x-flame COMMAND test-enemy-mr-x-flame)
add_executable(test-enemy-licker-escape pe_enemy_licker_escape_test.c)
target_link_libraries(test-enemy-licker-escape PRIVATE re-play-core)
target_compile_options(test-enemy-licker-escape PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-licker-escape COMMAND test-enemy-licker-escape)
add_executable(test-enemy-licker-hit pe_enemy_licker_hit_test.c)
target_link_libraries(test-enemy-licker-hit PRIVATE re-play-core)
target_compile_options(test-enemy-licker-hit PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-licker-hit COMMAND test-enemy-licker-hit)
add_executable(test-enemy-licker2-death pe_enemy_licker2_death_test.c)
target_link_libraries(test-enemy-licker2-death PRIVATE re-play-core)
target_compile_options(test-enemy-licker2-death PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-licker2-death COMMAND test-enemy-licker2-death)
add_executable(test-enemy-licker-death pe_enemy_licker_death_test.c)
target_link_libraries(test-enemy-licker-death PRIVATE re-play-core)
target_compile_options(test-enemy-licker-death PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-licker-death COMMAND test-enemy-licker-death)
add_executable(test-enemy-mr-x-cri pe_enemy_mr_x_cri_test.c)
target_link_libraries(test-enemy-mr-x-cri PRIVATE re-play-core)
target_compile_options(test-enemy-mr-x-cri PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-mr-x-cri COMMAND test-enemy-mr-x-cri)
add_executable(test-enemy-mr-x-where pe_enemy_mr_x_where_test.c)
target_link_libraries(test-enemy-mr-x-where PRIVATE re-play-core)
target_compile_options(test-enemy-mr-x-where PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-mr-x-where COMMAND test-enemy-mr-x-where)
add_executable(test-enemy-mr-x-walk pe_enemy_mr_x_walk_test.c)
target_link_libraries(test-enemy-mr-x-walk PRIVATE re-play-core)
target_compile_options(test-enemy-mr-x-walk PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-mr-x-walk COMMAND test-enemy-mr-x-walk)
add_executable(test-enemy-mr-x pe_enemy_mr_x_test.c re_host_none.c)
target_link_libraries(test-enemy-mr-x PRIVATE re-play-core)
target_compile_options(test-enemy-mr-x PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-mr-x COMMAND test-enemy-mr-x)
add_executable(test-enemy-rush pe_enemy_rush_test.c)
target_link_libraries(test-enemy-rush PRIVATE re-play-core)
target_compile_options(test-enemy-rush PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-rush COMMAND test-enemy-rush)
add_executable(test-enemy-gait pe_enemy_gait_test.c)
target_link_libraries(test-enemy-gait PRIVATE re-play-core)
target_compile_options(test-enemy-gait PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-gait COMMAND test-enemy-gait)
add_executable(test-enemy-ivy pe_enemy_ivy_test.c)
target_link_libraries(test-enemy-ivy PRIVATE re-play-core)
target_compile_options(test-enemy-ivy PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-ivy COMMAND test-enemy-ivy)
add_executable(test-enemy-partner pe_enemy_partner_test.c)
target_link_libraries(test-enemy-partner PRIVATE re-play-core)
target_compile_options(test-enemy-partner PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-partner COMMAND test-enemy-partner)

# RE2's moth and G's fourth form taking to a wall.
add_executable(test-enemy-cling pe_enemy_cling_test.c)
target_link_libraries(test-enemy-cling PRIVATE re-play-core)
target_compile_options(test-enemy-cling PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-cling COMMAND test-enemy-cling)

# RE2's lickers on walls and ceilings: hanging, climbing, going round, stepping down and falling off.
add_executable(test-enemy-climb pe_enemy_climb_test.c)
target_link_libraries(test-enemy-climb PRIVATE re-play-core)
target_compile_options(test-enemy-climb PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-climb COMMAND test-enemy-climb)

# RE2's giant spider on ceilings and walls: crossing between them, charging, spitting and falling.
add_executable(test-enemy-spider pe_enemy_spider_test.c)
target_link_libraries(test-enemy-spider PRIVATE re-play-core)
target_compile_options(test-enemy-spider PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-spider COMMAND test-enemy-spider)
# RE2's crow in the air: waking, taking off, walls, going for her and being shot down.
add_executable(test-enemy-crow pe_enemy_crow_test.c)
target_link_libraries(test-enemy-crow PRIVATE re-play-core)
target_compile_options(test-enemy-crow PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-crow COMMAND test-enemy-crow)

# RE2's cockroaches in their pipe: on its wall, flying at her, clinging, dropping, crushed, and her death of them.
add_executable(test-enemy-roach pe_enemy_roach_test.c)
target_link_libraries(test-enemy-roach PRIVATE re-play-core)
target_compile_options(test-enemy-roach PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-roach COMMAND test-enemy-roach)

# RE2's dog and moth larvae: when they leap, bite and spit, and that a larva takes no life.
add_executable(test-enemy-beasts pe_enemy_beasts_test.c)
target_link_libraries(test-enemy-beasts PRIVATE re-play-core)
target_compile_options(test-enemy-beasts PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-beasts COMMAND test-enemy-beasts)

# What RE2's enemies do to her in the room, for fights that start with a blow that landed.
add_executable(test-enemy-room pe_enemy_room_test.c)
target_link_libraries(test-enemy-room PRIVATE re-play-core)
target_compile_options(test-enemy-room PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-room COMMAND test-enemy-room)

# Shared import library dispatch (pe.import service + local fallback).
add_executable(test-re-import-kit pe_re_import_test.c)
target_link_libraries(test-re-import-kit PRIVATE re-play-core)
target_compile_options(test-re-import-kit PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME re-import-kit COMMAND test-re-import-kit)

# Game pack enumeration and per-game menu options.
add_executable(test-re-game-options pe_re_game_options_test.c re_host_none.c)
target_link_libraries(test-re-game-options PRIVATE re-play-core)
target_compile_options(test-re-game-options PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME re-game-options COMMAND test-re-game-options)

# Enemies that get onto her: RE2's crow, the adult G's young and the moth on the shared grip.
add_executable(test-enemy-grip pe_enemy_grip_test.c)
target_link_libraries(test-enemy-grip PRIVATE re-play-core)
target_compile_options(test-enemy-grip PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-grip COMMAND test-enemy-grip)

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
foreach(name mod_re_battle re_crowd re_gear_pe1 re_area re_story re_voice re_weapon_names re_shot)
    string(REPLACE "_" "-" test_name ${name})
    string(REGEX REPLACE "^mod-" "" test_name ${test_name})
    add_executable(test-${test_name} pe_${name}_test.c)
    target_link_libraries(test-${test_name} PRIVATE re-play-core)
    target_include_directories(test-${test_name} PRIVATE ../host-pe1)
    target_compile_options(test-${test_name} PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
    add_test(NAME ${test_name} COMMAND test-${test_name})
endforeach()
target_sources(test-re-gear-pe1 PRIVATE ../host-pe1/pe_re_gear.c ../host-pe1/pe_re_gear_re2.c)
target_sources(test-re-area PRIVATE ../host-pe1/pe_re_area_re2.c)
target_sources(test-re-shot PRIVATE ../host-pe1/pe_re_shot.c)
target_sources(test-re-story PRIVATE ../host-pe1/pe_re_story_files.c)
target_sources(test-re-weapon-names PRIVATE ../host-pe1/pe_re_weapon_names.c re_host_none.c)
target_link_libraries(test-re-story PRIVATE SDL3::SDL3-static)
target_sources(test-re-voice PRIVATE pe_re_fake_audio.c)          # a player without sound, for any test of the music player
target_link_libraries(test-re-voice PRIVATE SDL3::SDL3-static)
target_compile_definitions(test-re-story PRIVATE
    PE_RE_STORY_EXAMPLE="${CMAKE_CURRENT_SOURCE_DIR}/../docs/re_story_example/barry_at_kendos/pack.txt"
    PE_RE_STORY_GUIDE="${CMAKE_CURRENT_SOURCE_DIR}/../docs/RE_STORY_GUIDE.md"
    PE_RE_STORY_DRAFT="${CMAKE_CURRENT_SOURCE_DIR}/../story_drafts/aya")

# HD packs: the lookup on made-up folders, then the host's side with real files. PE_TEST_HD_PACKS=<a folder of
# packs> also checks every file a player's own pack names.
add_executable(test-hd-pack pe_hd_pack_test.c)
target_link_libraries(test-hd-pack PRIVATE re-play-core)
add_executable(test-hd-host pe_hd_host_test.c ../host-pe1/pe_hd_host.c)
target_link_libraries(test-hd-host PRIVATE re-play-core SDL3::SDL3-static)
target_include_directories(test-hd-host PRIVATE ../host-pe1)
add_executable(test-re-hd pe_re_hd_test.c ../host-pe1/pe_re_hd.c)
target_link_libraries(test-re-hd PRIVATE re-play-core)
target_include_directories(test-re-hd PRIVATE ../host-pe1)
add_executable(test-re-hd-models pe_re_hd_models_test.c ../host-pe1/pe_re_hd_models.c)
target_include_directories(test-re-hd-models PRIVATE $<TARGET_PROPERTY:re-play-core,INTERFACE_INCLUDE_DIRECTORIES> ../host-pe1)
# PE's key pocket set aside while a game whose keys sit in the bag is played (host-pe1/pe_re_key_pocket.c).
add_executable(test-re-key-pocket pe_re_key_pocket_test.c ../host-pe1/pe_re_key_pocket.c)
target_link_libraries(test-re-key-pocket PRIVATE re-play-core)
target_include_directories(test-re-key-pocket PRIVATE ../host-pe1 ../compat)
# Rows of Aya's menu an imported game has no use for (host-pe1/pe_re_menu_rows.c)
add_executable(test-re-menu-rows pe_re_menu_rows_test.c ../host-pe1/pe_re_menu_rows.c)
target_link_libraries(test-re-menu-rows PRIVATE re-play-core)
target_include_directories(test-re-menu-rows PRIVATE ../host-pe1 ../compat)
add_executable(test-re-shop-row pe_re_shop_row_test.c ../host-pe1/pe_re_shop_row.c)
target_link_libraries(test-re-shop-row PRIVATE re-play-core)
target_include_directories(test-re-shop-row PRIVATE ../host-pe1 ../compat)
add_executable(test-re-slip pe_re_slip_test.c ../host-pe1/pe_re_slip_pe1.c)
target_link_libraries(test-re-slip PRIVATE re-play-core)
target_include_directories(test-re-slip PRIVATE ../host-pe1 ../compat)
add_executable(test-re-own-things pe_re_own_things_test.c ../host-pe1/pe_re_own_things.c)
target_link_libraries(test-re-own-things PRIVATE re-play-core)
target_include_directories(test-re-own-things PRIVATE ../host-pe1 ../compat)
add_executable(test-re-stand-in pe_re_stand_in_test.c ../host-pe1/pe_re_stand_in_pe1.c)
target_link_libraries(test-re-stand-in PRIVATE re-play-core)
target_include_directories(test-re-stand-in PRIVATE ../host-pe1 ../compat)
# Battle recovery as PE's own menu, on a made-up fight and font
add_executable(test-re-recovery pe_re_recovery_test.c ../host-pe1/pe_re_recovery_pe1.c)
target_link_libraries(test-re-recovery PRIVATE re-play-core)
target_include_directories(test-re-recovery PRIVATE ../host-pe1)
# The points bought for a gun, through every way its PE copy is wiped
add_executable(test-re-weapon-plus pe_re_weapon_plus_test.c ../host-pe1/pe_re_weapons.c ../host-pe1/pe_re_gear.c ../host-pe1/pe_re_bag_room.c
    ../host-pe1/pe_re_gear_re2.c ../host-pe1/pe_re_row_fit.c ../host-pe1/pe_re_weapon_names.c re_host_none.c)
target_link_libraries(test-re-weapon-plus PRIVATE re-play-core)
target_include_directories(test-re-weapon-plus PRIVATE ../host-pe1 ../compat)
# RE2's items and ammo in Aya's PE bag, and out of the item box
add_executable(test-re-pocket pe_re_pocket_test.c ../host-pe1/pe_re_pocket_pe1.c ../host-pe1/pe_re_ammo.c ../host-pe1/pe_re_bag_room.c
    ../host-pe1/pe_re_gear.c ../host-pe1/pe_re_gear_re2.c ../host-pe1/pe_re_row_fit.c)
target_link_libraries(test-re-pocket PRIVATE re-play-core)
target_include_directories(test-re-pocket PRIVATE ../host-pe1 ../compat)
# The message that asks for a new scan after an update
add_executable(test-re-scan-notice pe_re_scan_notice_test.c ../host-pe1/pe_re_scan_notice.c re_host_none.c)
target_link_libraries(test-re-scan-notice PRIVATE re-play-core SDL3::SDL3-static)
target_include_directories(test-re-scan-notice PRIVATE ../host-pe1)
# A message's letters and pages, and the bottom and top pictures in PE's one layer
add_executable(test-re-told pe_re_told_test.c ../host-pe1/pe_re_layer.c)
target_link_libraries(test-re-told PRIVATE re-play-core)
target_include_directories(test-re-told PRIVATE ../host-pe1)
foreach(name hd-pack hd-host re-hd re-hd-models re-key-pocket re-menu-rows re-shop-row re-stand-in re-slip re-own-things re-recovery re-weapon-plus re-pocket re-scan-notice re-told)
    target_compile_options(test-${name} PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
    add_test(NAME ${name} COMMAND test-${name})
endforeach()

# RE-Play's script tables against the RE2 decompilation's (runtime/pe_re2_decomp.h): it reads the sources.
add_executable(test-re2-decomp pe_re2_decomp_test.c)
target_include_directories(test-re2-decomp PRIVATE ../runtime)
target_compile_definitions(test-re2-decomp PRIVATE PE_SOURCE_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/..")
add_test(NAME re2-decomp COMMAND test-re2-decomp "${CMAKE_CURRENT_SOURCE_DIR}/..")

# The whole runtime on a second, headless host. re-session: rooms, doors, items, saves, movies and scenes on
# made-up data. re-route: a scripted run of a game's story as a player would do it. PE_TEST_RE2_DISC names a
# Resident Evil 2 disc image: re-session then checks its rooms too, and without one re-route is skipped.
set(headless_sources pe_re_headless_host.c re_adapter_none.c ../host-pe1/pe_re_play_mod.c
    ../host-pe1/pe_re_story_files.c ../host-pe1/pe_re_scan_notice.c ../host-pe1/pe_trip_result.c
    ../host-pe1/pe_hd_host.c ../host-pe1/pe_re_hd_menu.c ../host-pe1/pe_re_hd.c
    ../host-pe1/pe_re_hd_models.c ${reader_sources})
# A scene's move sets, each read once
add_executable(test-re-clips pe_re_clips_test.c)
target_link_libraries(test-re-clips PRIVATE re-play-core)
add_test(NAME re-clips COMMAND test-re-clips)

# RE2's guns fired in a room with no fight on
add_executable(test-re-room-shot pe_re_shot_re2_test.c re_host_none.c)
target_link_libraries(test-re-room-shot PRIVATE re-play-core)
add_test(NAME re-room-shot COMMAND test-re-room-shot)

# RE-Play's saves on a made-up card with the game's own rules for a section
add_executable(test-re-card-saves pe_re_card_saves_test.c ../host-pe1/pe_re_card_saves.c re_host_none.c)
target_include_directories(test-re-card-saves PRIVATE ../host-pe1)
target_link_libraries(test-re-card-saves PRIVATE re-play-core)
target_compile_options(test-re-card-saves PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME re-card-saves COMMAND test-re-card-saves)
# The enemies' sound tables, each read once
add_executable(test-re-sound-tables pe_re_sound_tables_test.c re_host_none.c)
target_link_libraries(test-re-sound-tables PRIVATE re-play-core)
add_test(NAME re-sound-tables COMMAND test-re-sound-tables)
# The moves an enemy fights with, kept in its pack
add_executable(test-re-enemy-clips pe_re_enemy_clips_test.c ../host-pe1/pe_re_enemy_clips.c
    ${PE_SOURCE}/mods/pe_enemy_import/pe_enemy_build.c ${PE_SOURCE}/mods/pe_enemy_import/pe_enemy_pack.c)
target_link_libraries(test-re-enemy-clips PRIVATE re-play-core)
target_include_directories(test-re-enemy-clips PRIVATE ../host-pe1)
add_test(NAME re-enemy-clips COMMAND test-re-enemy-clips)
# Bodies that change shape
add_executable(test-re-shape pe_re_shape_test.c ../host-pe1/pe_re_tint.c ../host-pe1/pe_re_shapes.c ../host-pe1/pe_re_shapes_re2.c
    ${reader_sources} ${PE_SOURCE}/mods/pe_enemy_import/pe_enemy_build.c ${PE_SOURCE}/mods/pe_enemy_import/pe_enemy_pack.c)
target_link_libraries(test-re-shape PRIVATE re-play-core SDL3::SDL3-static)
target_include_directories(test-re-shape PRIVATE ../host-pe1 ../../src/pe_src_re2)
add_test(NAME re-shape COMMAND test-re-shape)
# The host room's own lights, out of the draw list
add_executable(test-re-host-sprites pe_re_host_sprites_test.c ../host-pe1/pe_re_host_sprites.c)
target_link_libraries(test-re-host-sprites PRIVATE re-play-core)
target_include_directories(test-re-host-sprites PRIVATE ../host-pe1)
add_test(NAME re-host-sprites COMMAND test-re-host-sprites)
add_executable(test-re-status-page pe_re_status_page_test.c ../host-pe1/pe_re_status_page.c)
target_link_libraries(test-re-status-page PRIVATE re-play-core)
target_include_directories(test-re-status-page PRIVATE ../host-pe1)
add_test(NAME re-status-page COMMAND test-re-status-page)
# A script's neck turn on the host's skeleton
add_executable(test-re-neck-turn pe_re_neck_turn_test.c ../host-pe1/pe_re_neck_turn.c)
target_link_libraries(test-re-neck-turn PRIVATE re-play-core)
target_include_directories(test-re-neck-turn PRIVATE ../host-pe1)
add_test(NAME re-neck-turn COMMAND test-re-neck-turn)
# Her face, hands and feet where the source's person has theirs, in a scene where they touch someone
add_executable(test-re-stage-touch pe_re_stage_touch_test.c ../host-pe1/pe_re_stage_touch.c)
target_link_libraries(test-re-stage-touch PRIVATE re-play-core)
target_include_directories(test-re-stage-touch PRIVATE ../host-pe1)
add_test(NAME re-stage-touch COMMAND test-re-stage-touch)
# The imported game's item pictures in the host's item lists
add_executable(test-re-row-icon pe_re_row_icon_test.c ../host-pe1/pe_re_row_icon.c)
target_link_libraries(test-re-row-icon PRIVATE re-play-core)
target_include_directories(test-re-row-icon PRIVATE ../host-pe1)
target_compile_definitions(test-re-row-icon PRIVATE pe_re_pics_get=test_pics_get pe_re_pics_keep=test_pics_keep
    pe_re_pics_clear=test_pics_clear)   # its own pictures
add_test(NAME re-row-icon COMMAND test-re-row-icon)
# A movement made by hand laid over a pose, and Sherry's throw
add_executable(test-re-gesture pe_re_gesture_test.c)
target_link_libraries(test-re-gesture PRIVATE re-play-core)
add_test(NAME re-gesture COMMAND test-re-gesture)
# Her hand with fingers, where a scene shows it close
add_executable(test-re-aya-hand pe_re_aya_hand_test.c ../host-pe1/pe_re_aya_hand.c)
target_link_libraries(test-re-aya-hand PRIVATE re-play-core)
target_include_directories(test-re-aya-hand PRIVATE ../host-pe1)
add_test(NAME re-aya-hand COMMAND test-re-aya-hand)
# A room's mirror: its glass, the image and whether the camera sees a body in it
add_executable(test-re-mirror pe_re_mirror_test.c)
target_link_libraries(test-re-mirror PRIVATE re-play-core)
target_compile_options(test-re-mirror PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME re-mirror COMMAND test-re-mirror)
# The player's model in the mirror
add_executable(test-re-mirror-pe1 pe_re_mirror_pe1_test.c ../host-pe1/pe_re_mirror_pe1.c)
target_link_libraries(test-re-mirror-pe1 PRIVATE re-play-core)
target_include_directories(test-re-mirror-pe1 PRIVATE ../host-pe1)
target_compile_options(test-re-mirror-pe1 PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME re-mirror-pe1 COMMAND test-re-mirror-pe1)
# The Super Tyrant blown apart
add_executable(test-re-blast pe_re_blast_test.c)
target_link_libraries(test-re-blast PRIVATE re-play-core)
add_test(NAME re-blast COMMAND test-re-blast)
# An item box's lid and a drawer looked into
add_executable(test-re-player-move pe_re_player_move_test.c re_host_none.c)
target_link_libraries(test-re-player-move PRIVATE re-play-core)
add_test(NAME re-player-move COMMAND test-re-player-move)
add_executable(test-re-fixture pe_re_fixture_test.c re_host_none.c)
target_link_libraries(test-re-fixture PRIVATE re-play-core)
add_test(NAME re-fixture COMMAND test-re-fixture)
# Death demo sequence & RE2 per-enemy wait/camera tables
add_executable(test-re-diedemo pe_re_diedemo_test.c)
target_link_libraries(test-re-diedemo PRIVATE re-play-core)
add_test(NAME re-diedemo COMMAND test-re-diedemo)
# The arms of G's last form, by RE2's numbers
add_executable(test-enemy-arm pe_enemy_arm_test.c)
target_link_libraries(test-enemy-arm PRIVATE re-play-core)
add_test(NAME enemy-arm COMMAND test-enemy-arm)
# The next room read ahead on a thread of its own
add_executable(test-re-ahead pe_re_ahead_test.c ../host-pe1/pe_re_ahead.c ../host-pe1/pe_re_worker.c)
target_link_libraries(test-re-ahead PRIVATE re-play-core SDL3::SDL3-static)
target_include_directories(test-re-ahead PRIVATE ../host-pe1)
add_test(NAME re-ahead COMMAND test-re-ahead)
set_tests_properties(re-ahead PROPERTIES TIMEOUT 120)

add_library(re-play-headless OBJECT ${headless_sources})
target_link_libraries(re-play-headless PUBLIC re-play-core re-story-builtin SDL3::SDL3-static)   # with the pack built into the mod
target_include_directories(re-play-headless PUBLIC ../host-pe1 ../../src/pe_src_re2)
target_compile_definitions(re-play-headless PUBLIC PE_INTERFACE_TEXT_FALLBACK=1)
target_compile_options(re-play-headless PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)

add_executable(test-re-session pe_mod_re_session_test.c)
add_executable(test-re-session-synth pe_mod_re_session_synth_test.c)
add_executable(test-re-aside pe_re_aside_test.c)
add_executable(test-re-beside pe_re_beside_test.c)
add_executable(test-re-session-actors pe_mod_re_session_actors_test.c)
add_executable(test-re-session-events pe_mod_re_session_events_test.c)
add_executable(test-re-session-world pe_mod_re_session_world_test.c)
add_executable(test-re-session-objects pe_mod_re_session_objects_test.c)
add_executable(test-re-session-ext pe_mod_re_session_ext_test.c)
add_executable(test-re-session-scripts pe_mod_re_session_scripts_test.c)
add_executable(test-re-shadow pe_re_shadow_test.c)              # every body's own floor shadow, RE2's sizes
add_executable(test-re-route pe_re_route_test.c pe_re_route_re2.c pe_re_route_cover.c pe_re_route_heap.c
    pe_re_route_trace.c pe_frame_cost.c)
foreach(name re-aside re-beside re-session re-session-synth re-session-actors re-session-events re-session-world re-session-objects re-session-ext re-session-scripts re-shadow re-route)
    target_link_libraries(test-${name} PRIVATE re-play-headless)
    target_compile_options(test-${name} PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
    add_test(NAME ${name} COMMAND test-${name})
endforeach()
set_tests_properties(re-session PROPERTIES TIMEOUT 600)
set_tests_properties(re-route PROPERTIES TIMEOUT 900 SKIP_RETURN_CODE 77)   # 77: no disc set

# RE2's status screen art on made-up files: the reader's own sources, handing over to the test
add_executable(test-re2-status-art pe_re2_status_art_test.c ../../src/pe_src_re2/world/pe_src_re2_files.c
    ../../src/pe_src_re2/world/pe_src_re2_objects.c ../../src/pe_src_re2/pe_src_re2_pld.c
    ../../sdk/import/world/pe_imp_pictures.c)
target_link_libraries(test-re2-status-art PRIVATE re-play-core)
target_include_directories(test-re2-status-art PRIVATE ../../src/pe_src_re2)
target_compile_definitions(test-re2-status-art PRIVATE pe_imp_emit=test_emit)
add_test(NAME re2-status-art COMMAND test-re2-status-art)

# RE2's menus drawn into a picture, no window; PE_TEST_RE2_DISC adds the disc's own item icons.
if(EXISTS ${PE_SOURCE}/mods/host/ui/pe_ui_raster.c)
    add_executable(test-re-ui-draw pe_re_ui_draw_test.c ../host-pe1/pe_re_ui_draw.c ../shim/re_ui_image.c
        ${PE_SOURCE}/mods/host/ui/pe_ui_raster.c ../../src/pe_src_re2/world/pe_src_re2_items.c
        ../../src/pe_src_re2/world/pe_src_re2_files.c ../../src/pe_src_re2/world/pe_src_re2_exe.c
        ../../src/pe_src_re2/world/pe_src_re2_objects.c ../../src/pe_src_re2/pe_src_re2_pld.c)
    target_link_libraries(test-re-ui-draw PRIVATE re-play-core SDL3::SDL3-static)
    target_include_directories(test-re-ui-draw PRIVATE ../host-pe1 ../../src/pe_src_re2 ${PE_SOURCE}/src/main)
    target_compile_definitions(test-re-ui-draw PRIVATE PE_INTERFACE_TEXT_FALLBACK=1
        PE_RE_STORY_EXAMPLE="${CMAKE_CURRENT_SOURCE_DIR}/../docs/re_story_example/barry_at_kendos/pack.txt")
    target_compile_options(test-re-ui-draw PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG;/O2,-UNDEBUG;-O2>)
    add_test(NAME re-ui-draw COMMAND test-re-ui-draw)
endif()
add_test(NAME menu-names COMMAND ${CMAKE_COMMAND} -DPLUGIN=${CMAKE_CURRENT_SOURCE_DIR}/.. -P ${CMAKE_CURRENT_SOURCE_DIR}/check_menu_names.cmake)

# Code checks (no compiler needed): each check on the tree, then the check itself on a made-up tree, so a
# check that stops seeing what it refuses fails too. game-names: shared code never asks which game by name.
set(code_checks_dir ${CMAKE_CURRENT_SOURCE_DIR}/../cmake)
function(re_code_check name check guard_test)
    add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} -P ${code_checks_dir}/${check})
    add_test(NAME ${name}-guard COMMAND ${CMAKE_COMMAND} -Dguard=${code_checks_dir}/${check}
             -P ${CMAKE_CURRENT_SOURCE_DIR}/${guard_test})
    set_tests_properties(${name}-guard PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endfunction()
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)          # features written and never connected (tools/audit/unwired_known.txt)
    add_test(NAME re-unwired COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/../tools/audit/re_play_unwired.py)
    add_test(NAME re-unread COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/../tools/audit/re_play_unread.py)
    add_test(NAME re-proof COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/../tools/audit/re_play_proof.py)
    add_test(NAME re-audit-tools COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/re_audit_tools_test.py)
endif()
re_code_check(re-game-names CheckGameNames.cmake pe_game_names_guard_test.cmake)
re_code_check(re-raw-reads CheckRawReads.cmake pe_raw_reads_guard_test.cmake)
re_code_check(re-portability CheckRePortability.cmake pe_re_portability_guard_test.cmake)
re_code_check(re-host-tail CheckReHostTail.cmake pe_re_host_tail_guard_test.cmake)
re_code_check(re-vram-writes CheckVramWrites.cmake pe_vram_writes_guard_test.cmake)
re_code_check(re-her-way CheckHerWay.cmake pe_her_way_guard_test.cmake)
# known crash patterns, by grep: its self-test names the check and a folder of its own
add_test(NAME re-hazards COMMAND ${CMAKE_COMMAND} -P ${code_checks_dir}/CheckReHazards.cmake)
add_test(NAME re-hazards-guard COMMAND ${CMAKE_COMMAND} -Dcheck=${code_checks_dir}/CheckReHazards.cmake
         -Dwork=${CMAKE_CURRENT_BINARY_DIR}/re-hazards-guard -P ${CMAKE_CURRENT_SOURCE_DIR}/pe_re_hazards_guard_test.cmake)

# A second ReHost adapter (host-stub/re_host_stub.c) with no PE1 headers, globals or libraries: the whole
# runtime runs on it, and its cut-host sweep answers every member of the adapter's table, so a host built
# before a member was appended still works (the build-time side is the re-host-tail check above).
add_executable(test-re-host-stub pe_re_host_stub_test.c ../host-stub/re_host_stub.c ../host-pe1/pe_trip_result.c
    ${PE_SOURCE}/mods/host/pe_mod_core.c ${PE_SOURCE}/mods/host/pe_mod_menu.c)
target_link_libraries(test-re-host-stub PRIVATE re-play-core SDL3::SDL3-static)
target_include_directories(test-re-host-stub PRIVATE ../host-stub ../host-pe1 ../../src/pe_src_re2)
target_compile_definitions(test-re-host-stub PRIVATE PE_RE_STUB_DIR="${CMAKE_CURRENT_BINARY_DIR}/re-host-stub")
target_compile_options(test-re-host-stub PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME re-host-stub COMMAND test-re-host-stub)

# The design and balance sims (tools/sims/): the design's model of the inventory, drops, band and life cut
# against the game pack's own tables, then a short run of the two whose report has no targets to miss. The
# preset check (re2_preset_check.py) fails on a missed target by design, so it is run by hand.
add_test(NAME re-sims COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_re2_design_check.py)
set_tests_properties(re-sims PROPERTIES ENVIRONMENT "PE_SOURCE=${PE_SOURCE}")   # checks the Overhaul prices copied in re2_bp_check.py
add_test(NAME re-sims-balance COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/../tools/sims/re2_balance_sim.py --trials 5)
add_test(NAME re-sims-partner COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/../tools/sims/re2_partner_check.py --trials 5)
add_test(NAME re-sims-design COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/../tools/sims/re2_design_check.py --trials 3)
# The balance check (tools/balance/), its sums only: playing needs the game
if(NOT WIN32)
    add_test(NAME re-balance COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_balance.py)
endif()

# The audits over a player's imported store (tools/audit/), each run by hand on a store. The sound audit
# (`pe-re-audio-audit <store root> [game]`) checks every clip, effect table, door and room bank by
# pe_re_audio.h; its test checks it builds and says plainly that an empty store has no clips.
add_executable(pe-re-audio-audit ../tools/audit/re_play_audio_audit.c re_host_none.c ${reader_sources})
target_link_libraries(pe-re-audio-audit PRIVATE re-play-core)
target_include_directories(pe-re-audio-audit PRIVATE ../../src/pe_src_re2)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/empty-store)
add_test(NAME re-audio-audit COMMAND pe-re-audio-audit ${CMAKE_CURRENT_BINARY_DIR}/empty-store re2)
set_tests_properties(re-audio-audit PROPERTIES PASS_REGULAR_EXPRESSION "can't read the re2 catalog|no clips found")
add_test(NAME re-audio-audit-usage COMMAND pe-re-audio-audit)
set_tests_properties(re-audio-audit-usage PROPERTIES WILL_FAIL TRUE)

# The room audit (`pe-re-room-audit <store root> [checkpoint.resave ...]`, tools/audit/re_play_rooms.py): every room
# as the player finds it against the room's own data. The test only checks that it says so when there is no store.
add_executable(pe-re-room-audit ../tools/audit/re_play_room_audit.c)
target_link_libraries(pe-re-room-audit PRIVATE re-play-headless)
add_test(NAME re-room-audit COMMAND pe-re-room-audit ${CMAKE_CURRENT_BINARY_DIR}/empty-store)
set_tests_properties(re-room-audit PROPERTIES PASS_REGULAR_EXPRESSION "no rooms in")

# The enemy animation audit (`pe-re-enemy-audit`, sorted by tools/re_play_animation_audit.py) poses every
# attack and named clip of an enemy pack with the game's own pack builder and loader (its files, compiled
# here, not copies), which read packs with cJSON as the game does.
include(FetchContent)
FetchContent_Declare(re_json URL https://github.com/DaveGamble/cJSON/archive/refs/tags/v1.7.19.tar.gz
    URL_HASH SHA256=7fa616e3046edfa7a28a32d5f9eacfd23f92900fe1f8ccd988c1662f30454562 SOURCE_SUBDIR re-unused)
FetchContent_MakeAvailable(re_json)
add_library(re-enemy-audit STATIC ../tools/audit/pe_re_enemy_audit.c ${PE_SOURCE}/mods/pe_enemy_import/pe_enemy_build.c
    ${PE_SOURCE}/mods/pe_enemy_import/pe_enemy_pack.c ${re_json_SOURCE_DIR}/cJSON.c ${reader_sources})
target_include_directories(re-enemy-audit PUBLIC ../tools/audit ${PE_SOURCE}/mods/pe_enemy_import ../../src/pe_src_re2
    ${re_json_SOURCE_DIR})
target_link_libraries(re-enemy-audit PUBLIC re-play-core)
add_executable(pe-re-enemy-audit ../tools/audit/re_play_enemy_audit_main.c)
target_link_libraries(pe-re-enemy-audit PRIVATE re-enemy-audit)
add_executable(test-re-enemy-audit pe_re_enemy_audit_test.c)
target_link_libraries(test-re-enemy-audit PRIVATE re-enemy-audit)
target_compile_options(test-re-enemy-audit PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME re-enemy-audit COMMAND test-re-enemy-audit ${CMAKE_CURRENT_BINARY_DIR}/empty-store)
add_test(NAME re-animation-audit COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_re_play_animation_audit.py)
# The RE2 trace diff (tools/trace/re2_trace_diff.py; plugin/docs/RE_PLAY_RE2_TRACE.md) needs a disc and the RE2
# port to compare; its test checks how it sorts what the port reports, with a stand-in for the port.
if(NOT WIN32)
    add_test(NAME re-trace-diff COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_re2_trace_diff.py)
endif()
add_executable(test-carrier pe_re_carrier_test.c re_host_none.c)
target_link_libraries(test-carrier PRIVATE re-play-core)
target_compile_options(test-carrier PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME re-carrier COMMAND test-carrier)

# G's fourth form on the ledges of its room: the spots it faces, when it goes up, across and down, and its jumps.
add_executable(test-enemy-g4 pe_enemy_g4_test.c)
target_link_libraries(test-enemy-g4 PRIVATE re-play-core)
target_compile_options(test-enemy-g4 PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-g4 COMMAND test-enemy-g4)

# G's first form: its swings, its rage, and how it runs for the edge of the room once beaten.
add_executable(test-enemy-g1 pe_enemy_g1_test.c)
target_link_libraries(test-enemy-g1 PRIVATE re-play-core)
target_compile_options(test-enemy-g1 PRIVATE $<IF:$<BOOL:${MSVC}>,/UNDEBUG,-UNDEBUG>)
add_test(NAME enemy-g1 COMMAND test-enemy-g1)
