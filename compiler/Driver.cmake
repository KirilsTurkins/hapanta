if(WIN32)
    # Release downloads are a development command. No HTTP or JSON runtime
    # is linked into the native finalizer or a distributed application.
    add_library(hap_fetch STATIC compiler/fetch/github.cpp compiler/fetch/https.cpp)
    target_compile_definitions(hap_fetch PRIVATE HAPANTA_VERSION="${PROJECT_VERSION}")
    target_include_directories(hap_fetch SYSTEM PRIVATE "${HAP_KITS}/Include/${HAP_SDK}/cppwinrt")
    target_link_libraries(hap_fetch PUBLIC hap_workspace PRIVATE winhttp runtimeobject oleaut32)
endif()

add_executable(hapanta
    compiler/driver/main.cpp
    compiler/driver/tools.cpp
    compiler/driver/release.cpp
    compiler/driver/libraries.cpp
    compiler/driver/library_json.cpp
    compiler/driver/workspace.cpp
    compiler/driver/workspace/cache.cpp
    compiler/driver/workspace/execution.cpp
    compiler/driver/workspace/outputs.cpp
    compiler/driver/workspace/report.cpp
    compiler/driver/workspace/target.cpp
    compiler/driver/options.cpp
    compiler/driver/outputs.cpp
    compiler/driver/build.cpp
    compiler/driver/inspection.cpp
    compiler/driver/analysis_json.cpp
    compiler/driver/checkpoints.cpp
    compiler/driver/project.cpp
    compiler/driver/account.cpp
    compiler/driver/create_project.cpp
    compiler/driver/standard.cpp
    compiler/driver/standard_index.cpp)
target_include_directories(hapanta PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(hapanta PRIVATE hap_analysis hap_pipeline hap_native hap_publish hap_release)
if(WIN32)
    target_sources(hapanta PRIVATE
        common/development.cpp
        compiler/driver/process.cpp
        compiler/driver/link.cpp)
    target_link_libraries(hapanta PRIVATE hap_fetch)
else()
    target_sources(hapanta PRIVATE
        common/posix/development.cpp
        compiler/driver/posix/process.cpp
        compiler/driver/posix/link.cpp)
    if(APPLE)
        # Resolve the selected Command Line Tools on this Mac, including
        # the matching SDK, even after an Xcode update.
        target_compile_definitions(hapanta PRIVATE HAP_LINK_DRIVER="/usr/bin/c++")
    else()
        target_compile_definitions(hapanta PRIVATE HAP_LINK_DRIVER="${CMAKE_CXX_COMPILER}")
    endif()
endif()
