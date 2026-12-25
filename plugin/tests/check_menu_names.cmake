# The shared menu files name no game: names, words and positions come from its pack and its skin (pe_re_skin.h).
# cmake -DPLUGIN=<plugin folder> -P check_menu_names.cmake
set(files runtime/pe_re_menu.c runtime/pe_re_menu.h runtime/pe_re_choice.c runtime/pe_re_choice.h runtime/pe_re_skin.h runtime/pe_re_skin_plain.c
    host-pe1/pe_re_ui_draw.c host-pe1/pe_re_ui_draw.h host-pe1/pe_re_ui_pe1.c host-pe1/pe_re_ui_pe1.h)
set(found 0)
foreach(name ${files})
    file(STRINGS ${PLUGIN}/${name} lines REGEX "(RE[1-3]|re[1-3]:|re[1-3]\"|_re[1-3]|Leon|Claire|HUNK|Raccoon|Umbrella|Dino)")
    foreach(line IN LISTS lines)
        message("${name}: ${line}")
        set(found 1)
    endforeach()
endforeach()
if(found)
    message(FATAL_ERROR "a shared menu file names a game: put it in the game's pack or skin")
endif()
