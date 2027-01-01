# CheckHerWay.cmake on a small tree: the two functions and comments pass; a bare rot_y is named with its file and line.
cmake_minimum_required(VERSION 3.16)
set(fixture "${CMAKE_CURRENT_BINARY_DIR}/her-way-guard-fixture")
file(REMOVE_RECURSE "${fixture}")
file(MAKE_DIRECTORY "${fixture}/host-pe1")
set(check "${CMAKE_COMMAND}" "-DROOT=${fixture}" -P "${guard}")
file(WRITE "${fixture}/host-pe1/pe_re_enemy_ok.c" [=[
/* rot_y in a comment is fine */
int pe_enemy_her_way(void) { return (aya->rot_y + 0x800) & 0xFFF; }
void pe_enemy_her_turned(int way) { aya->rot_y = way + 0x800; }
]=])
file(WRITE "${fixture}/host-pe1/pe_re_other.c" "int a(void) { return aya->rot_y; }\n")
execute_process(COMMAND ${check} RESULT_VARIABLE result ERROR_VARIABLE diagnostic)
if(NOT result STREQUAL "0")
    message(FATAL_ERROR "Guard rejected what is allowed:\n${diagnostic}")
endif()
file(WRITE "${fixture}/host-pe1/pe_re_enemy_bad.c" "int b(void) {\n    return aya->rot_y - f->facing;\n}\n")
execute_process(COMMAND ${check} RESULT_VARIABLE result ERROR_VARIABLE diagnostic)
if(result STREQUAL "0")
    message(FATAL_ERROR "Guard missed a bare rot_y")
endif()
string(FIND "${diagnostic}" "pe_re_enemy_bad.c:2: return aya->rot_y - f->facing;" at)
if(at EQUAL -1)
    message(FATAL_ERROR "Guard did not name the line:\n${diagnostic}")
endif()
