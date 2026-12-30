# Run the platform linker once, on the toolchain builder. Its output
# has no entry point or application. Only its first-party runtime sections
# and the OS link metadata are inputs to the destination linker.
add_executable(support_roots compiler/link/roots.cpp)
target_link_libraries(support_roots PRIVATE hap_artifact hap_object)
add_library(hap_platform STATIC compiler/link/platform.cpp)
target_link_libraries(hap_platform PUBLIC hap_artifact)
add_executable(support_collect compiler/link/collect.cpp)
target_link_libraries(support_collect PRIVATE hap_platform)
if(CMAKE_CONFIGURATION_TYPES)
    set(hap_bins "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>")
else()
    set(hap_bins "${CMAKE_CURRENT_BINARY_DIR}")
endif()
set(support_output "${PROJECT_BINARY_DIR}/support/$<CONFIG>")

# Decode the archive index once for all profiles. Retain individual platform
# links so a manifest change only relinks the window variants.
function(hap_prepare_support)
    set(support_catalog "${PROJECT_SOURCE_DIR}/common/support/profiles.def")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${support_catalog}")
    file(STRINGS "${support_catalog}" support_rules REGEX "^HAP_SUPPORT")
    set(profile_names "")
    set(support_roots_out "")
    set(support_sections "")
    set(support_archives "")
    foreach(rule IN LISTS support_rules)
        if(NOT rule MATCHES "^HAP_SUPPORT[(]([a-z]+), +([01]),")
            message(FATAL_ERROR "Unknown native support declaration: ${rule}")
        endif()
        list(APPEND profile_names "${CMAKE_MATCH_1}")
        set(prefix "${support_output}/${CMAKE_MATCH_1}")
        set(object "${prefix}.obj")
        set(names "${prefix}.names")
        set(sections "${prefix}.platform")
        set(extra "")
        if(CMAKE_MATCH_2)
            list(APPEND extra "${standard_dir}/window.res")
        endif()
        list(APPEND support_roots_out "${object}" "${names}")
        list(APPEND support_sections "${sections}")
        list(APPEND support_archives "${hap_bins}/hapanta-${CMAKE_MATCH_1}.hps")
        add_custom_command(OUTPUT "${sections}"
            COMMAND "${CMAKE_LINKER}" /nologo /machine:x64 /dll /noentry /noimplib /incremental:no
                /subsystem:console /include:wmain /include:hapanta_runtime_table /stack:8388608
                /opt:ref /opt:icf /dynamicbase /highentropyva /nxcompat /base:0x140000000
                "/out:${sections}" "/libpath:${HAP_MSVC_ROOT}/lib/x64"
                "/libpath:${HAP_SDK_LIB}/um/x64" "/libpath:${HAP_SDK_LIB}/ucrt/x64"
                "${object}" "$<TARGET_FILE:hap_core>" "$<TARGET_FILE:hap_shapes>" kernel32.lib crypt32.lib ${extra}
            DEPENDS "${object}" "${names}" hap_core hap_shapes ${extra}
            VERBATIM)
    endforeach()

    add_custom_command(OUTPUT ${support_roots_out}
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${support_output}"
        COMMAND "$<TARGET_FILE:support_roots>" "$<TARGET_FILE:hap_core>" "${support_output}"
        DEPENDS support_roots hap_core "${support_catalog}" VERBATIM)
    add_custom_command(OUTPUT ${support_archives}
        COMMAND "$<TARGET_FILE:support_collect>" "${support_output}" "${hap_bins}"
        DEPENDS support_collect ${support_sections} ${support_roots_out} VERBATIM)
    list(JOIN profile_names "," support_names)
    add_custom_command(OUTPUT "${support_output}/support.inc"
        COMMAND "${CMAKE_COMMAND}" "-Droot=${hap_bins}" "-Dout=${support_output}/support.inc" "-Dnames=${support_names}"
            -P "${PROJECT_SOURCE_DIR}/cmake/SupportStamp.cmake"
        DEPENDS ${support_archives} "${support_catalog}" cmake/SupportStamp.cmake VERBATIM)
    add_custom_target(native_support DEPENDS "${support_output}/support.inc")
endfunction()
hap_prepare_support()

add_library(hap_link STATIC compiler/link/native.cpp compiler/link/pe.cpp)
target_include_directories(hap_link PRIVATE "${support_output}")
target_link_libraries(hap_link PUBLIC hap_platform hap_release hap_finalize)
add_dependencies(hap_link native_support)

# The installation compiler links the same local optimizer and backend.
# No source, project, debugger, developer launcher or Microsoft SDK driver.
add_executable(hapanta_finalize compiler/worker/main.cpp)
set_target_properties(hapanta_finalize PROPERTIES OUTPUT_NAME "hapanta-finalize")
target_link_libraries(hapanta_finalize PRIVATE hap_link hap_native)
target_link_options(hapanta_finalize PRIVATE /OPT:REF /OPT:ICF)
hap_embed_edition(hapanta_finalize)
