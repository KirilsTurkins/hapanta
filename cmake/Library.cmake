# Ship the readable library. Resolution compiles only referenced equations
# and their private dependencies on the destination machine.
if(CMAKE_CONFIGURATION_TYPES)
    set(standard_dir "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/standard")
else()
    set(standard_dir "${CMAKE_CURRENT_BINARY_DIR}/standard")
endif()
if(WIN32)
    add_executable(provision compiler/host/provision.cpp)
    target_include_directories(provision PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(provision PRIVATE hap_native)
    target_compile_definitions(provision PRIVATE HAPANTA_VERSION="${PROJECT_VERSION}")
    add_custom_target(provision_local
        COMMAND "$<TARGET_FILE:provision>" "$<TARGET_FILE_DIR:provision>"
        DEPENDS provision VERBATIM)
    # Build the Windows UI resource once. A console-only application never
    # requests common controls, a graphical session or an application icon.
    add_custom_command(OUTPUT "${standard_dir}/window.res"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${standard_dir}"
        COMMAND "${HAP_KITS}/bin/${HAP_SDK}/x64/rc.exe" /nologo "/fo${standard_dir}/window.res" window.rc
        DEPENDS runtime/platform/window.rc runtime/platform/window.manifest
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/runtime/platform" VERBATIM)
    set(platform_sources "${standard_dir}/window.res")
endif()
set(HAP_LIBRARY_SOURCE_DIR "${PROJECT_SOURCE_DIR}/library")
include(cmake/Notices.cmake)
set(hap_notices "${PROJECT_BINARY_DIR}/notices/NOTICE.txt")
hap_component_notices("${hap_notices}")
add_custom_target(standard_sources
    DEPENDS ${platform_sources}
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${standard_dir}"
    COMMAND "${CMAKE_COMMAND}" "-Dsource=${HAP_LIBRARY_SOURCE_DIR}/packages"
        "-Ddestination=${standard_dir}/packages" "-Dbuild_root=${CMAKE_CURRENT_BINARY_DIR}"
        -P "${PROJECT_SOURCE_DIR}/cmake/StageSources.cmake"
    COMMAND "${CMAKE_COMMAND}" "-Ddocs=${PROJECT_SOURCE_DIR}/docs" "-Ddestination=${standard_dir}"
        "-Dbuild_root=${CMAKE_CURRENT_BINARY_DIR}" -P "${PROJECT_SOURCE_DIR}/cmake/StageGuides.cmake"
    COMMAND "${CMAKE_COMMAND}" "-Dsource=${PROJECT_SOURCE_DIR}/runtime" "-Dcommon=${PROJECT_SOURCE_DIR}/common"
        "-Ddestination=${standard_dir}/native" "-Dbuild_root=${CMAKE_CURRENT_BINARY_DIR}"
        -P "${PROJECT_SOURCE_DIR}/cmake/StageRuntime.cmake"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${HAP_STANDARD_INCLUDE_DIR}/common/standard.def"
        "${HAP_STANDARD_INCLUDE_DIR}/common/adapters.def"
        "${standard_dir}/native/common"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${PROJECT_SOURCE_DIR}/LICENSE"
        "${hap_notices}"
        "${standard_dir}"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${PROJECT_SOURCE_DIR}/LICENSES" "${standard_dir}/LICENSES"
    VERBATIM)
add_dependencies(hapanta hap_core standard_sources)
if(WIN32)
    add_dependencies(hapanta provision_local)
else()
    set(provider_dir "${CMAKE_CURRENT_BINARY_DIR}/providers/$<CONFIG>")
    set(providers "${provider_dir}/runtime_providers.inc")
    add_custom_command(OUTPUT "${providers}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${provider_dir}"
        COMMAND "${CMAKE_COMMAND}" "-Dnm=${CMAKE_NM}" "-Darchive=$<TARGET_FILE:hap_core>"
            "-Dapple=${APPLE}" "-Doutput=${providers}" -P "${PROJECT_SOURCE_DIR}/cmake/PosixProviders.cmake"
        DEPENDS hap_core "${PROJECT_SOURCE_DIR}/cmake/PosixProviders.cmake"
        VERBATIM)
    target_sources(hap_workspace PRIVATE "${providers}")
    target_include_directories(hap_workspace PRIVATE "${provider_dir}")
endif()
target_include_directories(hap_core BEFORE PRIVATE "${HAP_STANDARD_INCLUDE_DIR}")
target_include_directories(hap_core PUBLIC runtime compiler "${CMAKE_CURRENT_SOURCE_DIR}")
