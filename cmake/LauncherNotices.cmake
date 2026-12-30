# Attach the notices for the bundled compiler, platform and Go bootstrap
# once per toolchain. Publisher notices remain a part of the signed HIR.
function(hap_launcher_notices target notices)
    execute_process(COMMAND "${CMAKE_COMMAND}" -E env GOTOOLCHAIN=local GOWORK=off GOPROXY=off
        "${HAP_GO_EXECUTABLE}" env GOROOT
        OUTPUT_VARIABLE goroot OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
    file(TO_CMAKE_PATH "${goroot}" goroot)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${goroot}/LICENSE")
    file(READ "${goroot}/LICENSE" golicense)
    file(READ "${PROJECT_SOURCE_DIR}/LICENSES/Go.txt" bundled)
    if(NOT golicense STREQUAL bundled)
        message(FATAL_ERROR "The Go toolchain license differs from LICENSES/Go.txt. Review the Go notices.")
    endif()
    file(SIZE "${notices}" size)
    if(size GREATER 262144)
        message(FATAL_ERROR "Launcher component notices exceed the protocol limit")
    endif()
    get_filename_component(dir "${notices}" DIRECTORY)
    # Include the content identity in the RC so that incremental builds
    # always recompile the resource after an attribution changes.
    file(SHA256 "${notices}" digest)
    file(CONFIGURE OUTPUT "${dir}/components.rc"
        CONTENT "// @digest@\n41152 RCDATA \"NOTICE.txt\"\n" @ONLY)
    target_sources(${target} PRIVATE "${dir}/components.rc")
    target_include_directories(${target} PRIVATE "$<$<COMPILE_LANGUAGE:RC>:${dir}>")
endfunction()
