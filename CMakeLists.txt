cmake_minimum_required(VERSION 3.16)

# Which revision of the Waveshare ESP32-S3-Touch-AMOLED-1.8 to build for. The
# two ship under one product name and need different, mutually exclusive BSP
# versions, so this is a build-time choice; see boards/README.md.
#
#   idf.py build                                   # V1, in build/
#   idf.py -B build-v2 -DTAPTALK_BOARD=v2 build    # V2, in build-v2/
#
# tools/idf.sh does the same from TAPTALK_BOARD in the environment.
set(TAPTALK_BOARD "v1" CACHE STRING "Board revision: v1 (SH8601 + FT3168) or v2 (CO5300 + CST816)")
set_property(CACHE TAPTALK_BOARD PROPERTY STRINGS v1 v2)
if(NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/boards/${TAPTALK_BOARD}/taptalk_board")
    message(FATAL_ERROR "TAPTALK_BOARD='${TAPTALK_BOARD}': expected v1 or v2")
endif()
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/boards/${TAPTALK_BOARD}")

# Each board keeps its own sdkconfig and lock file, so building one never
# rewrites the other's. V1 keeps the default names.
if(NOT TAPTALK_BOARD STREQUAL "v1")
    set(SDKCONFIG "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.${TAPTALK_BOARD}")
endif()

# Version string = release number + short git hash (+ "-dirty" for an uncommitted
# tree), baked into the app descriptor so the firmware can show exactly which
# commit built it. app_desc->version is 32 bytes; this stays well under.
set(TAPTALK_RELEASE "0.2.0")
execute_process(
    COMMAND git rev-parse --short=7 HEAD
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    OUTPUT_VARIABLE GIT_HASH
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET)
execute_process(
    COMMAND git status --porcelain --untracked-files=no
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    OUTPUT_VARIABLE GIT_DIRTY
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET)
if(NOT GIT_HASH)
    set(GIT_HASH "nogit")
endif()
if(GIT_DIRTY)
    set(GIT_HASH "${GIT_HASH}-dirty")
endif()
set(PROJECT_VER "${TAPTALK_RELEASE}+${TAPTALK_BOARD}.${GIT_HASH}")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
if(NOT TAPTALK_BOARD STREQUAL "v1")
    idf_build_set_property(DEPENDENCIES_LOCK "${CMAKE_CURRENT_LIST_DIR}/dependencies.${TAPTALK_BOARD}.lock")
endif()
project(taptalk-keyboard)
