# Halo: the display driver, touch driver and UI engine of HaloWatch, used from the third_party/HaloWatch submodule.
#
# The submodule is never edited. Its library sources are copied into the build directory, every
# components/halo/patches/*.patch is applied to that copy in name order, and the copy is what gets compiled. A patch
# is a plain `git diff` taken at the root of the HaloWatch repository (paths like libraries/Halo/src/halo_frame.cpp).
# shim/ supplies the handful of Arduino-core functions Halo calls, over plain ESP-IDF.
set(HALO_REPO "${COMPONENT_DIR}/../../third_party/HaloWatch")
get_filename_component(HALO_REPO "${HALO_REPO}" ABSOLUTE)
set(HALO_UPSTREAM "${HALO_REPO}/libraries/Halo/src")
set(HALO_STAGE "${CMAKE_BINARY_DIR}/halo_src")
set(HALO_SRC_DIR "${HALO_STAGE}/libraries/Halo/src")

set(HALO_MODULES core display draw frame list nav power powerlab roll rtc touch ui audio)
set(HALO_SRCS)
foreach(m ${HALO_MODULES})
    list(APPEND HALO_SRCS "${HALO_SRC_DIR}/halo_${m}.cpp")
endforeach()

# The first pass over the components only collects requirements; the files are staged in the real one.
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    if(NOT EXISTS "${HALO_UPSTREAM}/Halo.h")
        message(FATAL_ERROR "Halo not found at ${HALO_UPSTREAM}.\n"
                            "Run: git submodule update --init third_party/HaloWatch")
    endif()
    file(GLOB HALO_UPSTREAM_FILES "${HALO_UPSTREAM}/*")
    file(GLOB HALO_PATCHES "${COMPONENT_DIR}/patches/*.patch")
    list(SORT HALO_PATCHES)

    file(REMOVE_RECURSE "${HALO_STAGE}")
    file(MAKE_DIRECTORY "${HALO_SRC_DIR}")
    file(COPY ${HALO_UPSTREAM_FILES} DESTINATION "${HALO_SRC_DIR}")
    foreach(p ${HALO_PATCHES})
        # The ceiling keeps git from finding the repository the build directory sits in, so the patch's paths are
        # taken from the staged copy's root and nowhere else.
        execute_process(
            COMMAND ${CMAKE_COMMAND} -E env "GIT_CEILING_DIRECTORIES=${CMAKE_BINARY_DIR}"
                    git apply --whitespace=nowarn "${p}"
            WORKING_DIRECTORY "${HALO_STAGE}"
            RESULT_VARIABLE halo_patch_rc
            ERROR_VARIABLE halo_patch_err)
        if(NOT halo_patch_rc EQUAL 0)
            message(FATAL_ERROR "Halo patch does not apply: ${p}\n${halo_patch_err}\n"
                                "The submodule has probably moved; refresh the patch against its new sources.")
        endif()
        get_filename_component(halo_patch_name "${p}" NAME)
        message(STATUS "Halo: applied ${halo_patch_name}")
    endforeach()
    # Stage again whenever the submodule's sources or the patch set change.
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${HALO_UPSTREAM_FILES} ${HALO_PATCHES}
                 "${COMPONENT_DIR}/patches")
endif()

idf_component_register(
    SRCS ${HALO_SRCS} "shim/arduino_shim.cpp"
    INCLUDE_DIRS "${HALO_SRC_DIR}" "shim"
    # Public: Halo.h and the shim's Arduino.h include these, so whoever includes Halo.h needs their paths too.
    REQUIRES esp_timer esp_driver_gpio
    PRIV_REQUIRES esp_driver_spi esp_driver_i2c esp_driver_i2s esp_driver_tsens esp_pm esp_hw_support
)

# Built as the Arduino core builds it: -Os, with the hot files raising themselves to O3 by #pragma, whatever the
# project's own level. -Wno-volatile: C++20 deprecates ++ and compound assignment on volatile, which Halo uses
# throughout; the Arduino build runs with -w and never sees those.
target_compile_options(${COMPONENT_LIB} PRIVATE -Os -Wno-volatile)
