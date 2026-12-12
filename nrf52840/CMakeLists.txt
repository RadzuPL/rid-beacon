# SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(rid_beacon_nrf52840)

file(READ ${CMAKE_CURRENT_LIST_DIR}/../version.txt RID_VERSION)
string(STRIP "${RID_VERSION}" RID_VERSION)

set(ODID ${CMAKE_CURRENT_LIST_DIR}/../components/opendroneid/opendroneid-core-c/libopendroneid)

target_sources(app PRIVATE
    src/main.c
    src/nmea.c
    src/fix.c
    src/gps.c
    src/config.c
    src/rid.c
    src/shell.c
    # Encoder only; wifi.c is not needed (no Wi-Fi on the nRF52840)
    ${ODID}/opendroneid.c
)
target_sources_ifdef(CONFIG_RID_SIM app PRIVATE src/sim.c)
target_include_directories(app PRIVATE src ${ODID})
target_compile_definitions(app PRIVATE RID_VERSION="v${RID_VERSION}" ODID_AUTH_MAX_PAGES=1)
set_source_files_properties(${ODID}/opendroneid.c PROPERTIES COMPILE_OPTIONS "-Wno-unused-function;-Wno-format;-Wno-double-promotion")
