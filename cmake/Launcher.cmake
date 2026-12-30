# Build the baseline Windows Go bootstrap once for this toolchain.
# A publisher only needs hapanta, the template, the worker and support.
find_program(HAP_GO_EXECUTABLE NAMES go
    HINTS "${CMAKE_CURRENT_SOURCE_DIR}/build/tools/go/bin"
    DOC "Go 1.22 or newer for Hapanta launcher and application tests" REQUIRED)
include(cmake/LauncherNotices.cmake)
hap_launcher_notices(hapanta_finalize "${hap_notices}")
file(GLOB_RECURSE launcher_sources CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/tools/launcher/*.go")
list(FILTER launcher_sources EXCLUDE REGEX "_test[.]go$")
set(launcher_stamp "${CMAKE_CURRENT_BINARY_DIR}/launcher/$<CONFIG>")
set(launcher_template "${hap_bins}/hapanta-launcher.exe")
add_custom_command(OUTPUT "${launcher_stamp}/bundle.inc" "${launcher_template}"
    COMMAND "${CMAKE_COMMAND}" "-Dgo=${HAP_GO_EXECUTABLE}" "-Dtemplate=${launcher_template}"
        "-Drelease=${PROJECT_VERSION}" "-Dworker=$<TARGET_FILE:hapanta_finalize>" "-Dinclude=${launcher_stamp}/bundle.inc"
        -P "${PROJECT_SOURCE_DIR}/cmake/BuildLauncher.cmake"
    DEPENDS hapanta_finalize ${launcher_sources}
        VERSION.txt tools/launcher/go.work tools/launcher/go.mod
        compiler/tests/go.mod cmake/BuildLauncher.cmake
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}" VERBATIM)
add_custom_target(launcher_template DEPENDS "${launcher_stamp}/bundle.inc" "${launcher_template}")

target_sources(hapanta PRIVATE compiler/driver/bundle.cpp)
target_include_directories(hapanta PRIVATE "${launcher_stamp}")
target_link_libraries(hapanta PRIVATE hap_link cabinet)
add_dependencies(hapanta launcher_template)
