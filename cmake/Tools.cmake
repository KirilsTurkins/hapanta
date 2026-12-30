if(CMAKE_CONFIGURATION_TYPES)
    set(tool_dir "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>")
else()
    set(tool_dir "${CMAKE_CURRENT_BINARY_DIR}")
endif()

# The generator owns the templates and operator files used by hapanta new.
add_custom_target(tool_sources
    COMMAND "${CMAKE_COMMAND}" "-Dsource=${PROJECT_SOURCE_DIR}/tools/starters"
        "-Ddestination=${tool_dir}/tools/starters" "-Dbuild_root=${CMAKE_CURRENT_BINARY_DIR}"
        -P "${PROJECT_SOURCE_DIR}/cmake/StageSources.cmake"
    COMMAND "${CMAKE_COMMAND}" "-Dsource=${PROJECT_SOURCE_DIR}/tools/accounts"
        "-Ddestination=${tool_dir}/tools/accounts" "-Dbuild_root=${CMAKE_CURRENT_BINARY_DIR}"
        -P "${PROJECT_SOURCE_DIR}/cmake/StageSources.cmake"
    VERBATIM)
add_dependencies(hapanta tool_sources)

if(WIN32)
    set(tool_support native_support)
else()
    set(tool_support hap_core hap_shapes)
endif()

# Let the Hapanta driver select the project, output and version resource.
set(hap_builder "$<TARGET_FILE:hapanta>" run "${PROJECT_SOURCE_DIR}/tools/builder"
    --grant "spawn=set|compiler|$<TARGET_FILE:hapanta>|${PROJECT_SOURCE_DIR}")
file(GLOB_RECURSE tool_inputs CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/tools/builder/*.hap" "${HAP_LIBRARY_SOURCE_DIR}/packages/*.hap")

function(hap_tool name project)
    set(root "${PROJECT_SOURCE_DIR}/tools/${project}")
    file(GLOB_RECURSE sources CONFIGURE_DEPENDS RELATIVE "${root}" "${root}/*.hap")
    list(FILTER sources EXCLUDE REGEX "(^|/)([.]hapanta|tests)/|^(checks|tests)[.]hap$")
    list(TRANSFORM sources PREPEND "${root}/")
    set(executable "${tool_dir}/hapanta-${name}${CMAKE_EXECUTABLE_SUFFIX}")
    add_custom_command(OUTPUT "${executable}"
        COMMAND ${hap_builder} -- "$<TARGET_FILE:hapanta>" build ${project}
        DEPENDS hapanta ${tool_support} ${sources} ${tool_inputs} "${PROJECT_SOURCE_DIR}/VERSION.txt"
        VERBATIM)
    add_custom_target(${name} DEPENDS "${executable}")
endfunction()

hap_tool(fmt formatter)
add_custom_target(formatter ALL DEPENDS fmt)

hap_tool(lsp lsp)
hap_tool(dap dap)
hap_tool(lint linter)
add_custom_target(linter ALL DEPENDS lint)

add_custom_target(protocol_tools ALL)
add_dependencies(protocol_tools lsp dap)
