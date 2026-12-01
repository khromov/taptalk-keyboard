cmake_minimum_required(VERSION 3.16)

# Version string = release number + short git hash (+ "-dirty" for an uncommitted
# tree), baked into the app descriptor so the firmware can show exactly which
# commit built it. app_desc->version is 32 bytes; this stays well under.
#
# CMake runs this only when it configures, so on its own an incremental build
# would keep the commit the build directory was first configured at.
# tools/idf.sh therefore reads git on the host for every build and passes the
# result as TAPTALK_GIT_REV; a changed value makes idf.py configure again. The
# git calls below are for a direct `idf.py build` in a fresh checkout, which is
# what CI does.
set(TAPTALK_RELEASE "0.2.0")
if(TAPTALK_GIT_REV)
    set(GIT_HASH "${TAPTALK_GIT_REV}")
else()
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
endif()
set(PROJECT_VER "${TAPTALK_RELEASE}+${GIT_HASH}")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(taptalk-keyboard)
