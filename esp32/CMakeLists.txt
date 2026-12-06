cmake_minimum_required(VERSION 3.16)

# opendroneid-core-c, shared with the nRF52840 build
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../components")

# One version for the whole repository
file(READ "${CMAKE_CURRENT_LIST_DIR}/../version.txt" PROJECT_VER)
string(STRIP "${PROJECT_VER}" PROJECT_VER)
set(PROJECT_VER "v${PROJECT_VER}")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(rid-beacon)
