# Run the raw-read checker on a small tree: safe reads must pass, each unsafe kind must be named.
cmake_minimum_required(VERSION 3.16)
set(fixture "${CMAKE_CURRENT_BINARY_DIR}/raw-reads-guard-fixture")
file(REMOVE_RECURSE "${fixture}")
file(MAKE_DIRECTORY "${fixture}/plugin/runtime" "${fixture}/sdk/import/core" "${fixture}/plugin/import" "${fixture}/src/pe_src_re2/world")
set(check "${CMAKE_COMMAND}" "-DROOT=${fixture}" -P "${guard}")

file(WRITE "${fixture}/plugin/runtime/fixture.c" [=[
/* *(uint16_t *)(p + 1) in a comment is fine */
const char *s = "*(int *)p and } X_REC; in a string";
typedef struct { unsigned char a; unsigned char b[2]; } OK_REC;
PE_BYTES_VIEW_CHECK(OK_REC, 3);
int own(int *w) { return *(ULONG *)&w[0]; }
]=])
file(WRITE "${fixture}/sdk/import/core/fixture.h" "static inline int pe_le16x(int v) { return v; }\n")
file(WRITE "${fixture}/src/pe_src_re2/world/fixture.c" "int ok;\n")
file(WRITE "${fixture}/sdk/import/core/copied.c" "static uint32_t get32(const uint8_t *p) { return p[0]; }\n")

execute_process(COMMAND ${check} RESULT_VARIABLE result ERROR_VARIABLE diagnostic)
if(NOT result STREQUAL "0")
    message(FATAL_ERROR "Guard rejected safe reads:\n${diagnostic}")
endif()

file(APPEND "${fixture}/plugin/runtime/fixture.c" [=[
typedef struct { short a; } BAD_REC;
int bad(const unsigned char *p) { return *(uint16_t *)(p + 3); }
]=])
file(APPEND "${fixture}/sdk/import/core/copied.c" "int q(const char *b) { return *(uint16_t *)(b + 1); }\n")
file(WRITE "${fixture}/plugin/import/fixture.c" "int p(const char *b) { return *(const uint32_t *)(b + 1); }\n")
file(APPEND "${fixture}/src/pe_src_re2/world/fixture.c"
    "static uint32_t rd32(const uint8_t *p) { return p[0]; }\n")
execute_process(COMMAND ${check} RESULT_VARIABLE result ERROR_VARIABLE diagnostic)
if(result STREQUAL "0")
    message(FATAL_ERROR "Guard missed unsafe reads")
endif()
foreach(expected "raw cast *(uint16_t *)" "plugin/import/fixture.c: raw cast" "sdk/import/core/copied.c: raw cast" "BAD_REC is laid over game bytes" "its own byte reader static uint32_t rd32")
    string(FIND "${diagnostic}" "${expected}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "Guard did not name: ${expected}\n${diagnostic}")
    endif()
endforeach()
string(FIND "${diagnostic}" "copied.c: its own" at)
if(NOT at EQUAL -1)
    message(FATAL_ERROR "Guard named the copied importer's own reader:\n${diagnostic}")
endif()
string(FIND "${diagnostic}" "OK_REC" at)
if(NOT at EQUAL -1)
    message(FATAL_ERROR "Guard named a checked record:\n${diagnostic}")
endif()
