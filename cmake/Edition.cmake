# Freeze an independent standard edition into the publisher and worker.
# This runs at toolchain build time. Customer installs never read sources.
if(WIN32)
    enable_language(RC)
    set(edition_type "rc")
else()
    set(edition_type "S")
endif()
add_library(hap_edition STATIC compiler/release/edition.cpp)
target_link_libraries(hap_edition PUBLIC hap_graph PRIVATE hap_catalog)
add_executable(edition_index compiler/release/edition_index.cpp)
target_link_libraries(edition_index PRIVATE hap_edition hap_workspace)
set(edition_output "${PROJECT_BINARY_DIR}/trusted/$<CONFIG>")
set(edition_resource "${edition_output}/hapanta-edition.${edition_type}")
set(edition_data "${edition_output}/hapanta-edition.bin")
file(GLOB_RECURSE edition_inputs CONFIGURE_DEPENDS
    "${HAP_LIBRARY_SOURCE_DIR}/packages/*.hap" "${HAP_LIBRARY_SOURCE_DIR}/packages/public.def")
add_custom_command(OUTPUT "${edition_data}" "${edition_resource}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${edition_output}"
    COMMAND "$<TARGET_FILE:edition_index>" "${HAP_LIBRARY_SOURCE_DIR}" "${edition_data}" "${edition_resource}"
    DEPENDS edition_index ${edition_inputs}
    VERBATIM)
add_custom_target(verified_edition DEPENDS "${edition_data}" "${edition_resource}")

function(hap_embed_edition target)
    add_dependencies(${target} verified_edition)
    target_sources(${target} PRIVATE "${edition_resource}")
    target_include_directories(${target} PRIVATE "$<$<COMPILE_LANGUAGE:RC,ASM>:${edition_output}>")
    target_link_libraries(${target} PRIVATE hap_edition)
endfunction()

hap_embed_edition(hapanta)
