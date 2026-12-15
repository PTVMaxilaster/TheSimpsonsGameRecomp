cmake_minimum_required(VERSION 3.20)
project(ps4_mesa_link_probe LANGUAGES C CXX)

# Exercise the same helper used by simpsons/CMakeLists.txt, but keep this
# probe independent of game assets and the full application dependency graph.
set(REXGLUE_PLATFORM_ORBIS ON)
add_executable(ps4_mesa_link_probe main.c)
include("${CMAKE_CURRENT_LIST_DIR}/../../mesa-link.cmake")
simpsons_link_ps4_mesa(ps4_mesa_link_probe)
