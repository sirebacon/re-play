# Programs that work out a pack's own file names for a game's assets, so nothing has to be compared by eye.
#   cmake -S tools/hd/names -B build/hd-names && cmake --build build/hd-names
cmake_minimum_required(VERSION 3.16)
project(re_hd_names C)
set(CMAKE_C_STANDARD 11)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
add_executable(re2-pc-names re2_pc_names.c)
add_executable(re2-pc-texture-names re2_pc_texture_names.c)
