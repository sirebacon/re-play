# The game's import library, compiled into the plugin: RE-Play reads the import store and a disc
# itself. These are the library's own files from the game's tree (PE_SOURCE), not copies.
set(pe_import_sources
    ${PE_SOURCE}/mods/import/core/pe_imp_akao.c
    ${PE_SOURCE}/mods/import/core/pe_imp_anim.c
    ${PE_SOURCE}/mods/import/core/pe_imp_bake.c
    ${PE_SOURCE}/mods/import/core/pe_imp_disc.c
    ${PE_SOURCE}/mods/import/core/pe_imp_disc_pool.c
    ${PE_SOURCE}/mods/import/core/pe_imp_ff8_img.c
    ${PE_SOURCE}/mods/import/core/pe_imp_fit.c
    ${PE_SOURCE}/mods/import/core/pe_imp_guess.c
    ${PE_SOURCE}/mods/import/core/pe_imp_imageset.c
    ${PE_SOURCE}/mods/import/core/pe_imp_json.c
    ${PE_SOURCE}/mods/import/core/pe_imp_model.c
    ${PE_SOURCE}/mods/import/core/pe_imp_packs.c
    ${PE_SOURCE}/mods/import/core/pe_imp_recognise.c
    ${PE_SOURCE}/mods/import/core/pe_imp_record.c
    ${PE_SOURCE}/mods/import/core/pe_imp_registry.c
    ${PE_SOURCE}/mods/import/core/pe_imp_rig.c
    ${PE_SOURCE}/mods/import/core/pe_imp_rofs.c
    ${PE_SOURCE}/mods/import/core/pe_imp_scan_mt.c
    ${PE_SOURCE}/mods/import/core/pe_imp_seq.c
    ${PE_SOURCE}/mods/import/core/pe_imp_sha256.c
    ${PE_SOURCE}/mods/import/core/pe_imp_song.c
    ${PE_SOURCE}/mods/import/core/pe_imp_sound.c
    ${PE_SOURCE}/mods/import/core/pe_imp_store.c
    ${PE_SOURCE}/mods/import/core/pe_imp_weapon.c
    ${PE_SOURCE}/mods/import/core/pe_imp_weapon_take.c
    ${PE_SOURCE}/mods/import/core/pe_imp_xa.c
    ${PE_SOURCE}/mods/import/targets/pe1/pe_imp_pe_disc.c
    ${PE_SOURCE}/mods/import/targets/pe1/pe_imp_pe_model.c
    ${PE_SOURCE}/mods/import/targets/pe1/pe_imp_pe_retarget.c
    )
# The sound decoder is the add-on's copy: it stops at a sound's loop end, which the game's doesn't yet.
list(APPEND pe_import_sources ${CMAKE_CURRENT_LIST_DIR}/../sdk/import/core/pe_imp_spu.c)
