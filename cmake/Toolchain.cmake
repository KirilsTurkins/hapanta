set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(CMAKE_CROSSCOMPILING OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Build Hapanta on the native 64-bit target host.")
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang" OR
       NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|x86_64)$" OR
       (CMAKE_OSX_ARCHITECTURES AND NOT CMAKE_OSX_ARCHITECTURES STREQUAL CMAKE_SYSTEM_PROCESSOR))
        message(FATAL_ERROR "Use the native Apple toolchain for the current Intel or Apple Silicon Mac.")
    endif()
    # Refuse a translated development shell as well as an explicit foreign target.
    execute_process(COMMAND /usr/sbin/sysctl -in sysctl.proc_translated
        OUTPUT_VARIABLE translated OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(translated STREQUAL "1")
        message(FATAL_ERROR "Start a native terminal to build Hapanta on Apple Silicon.")
    endif()
    # Apple Clang versions overlap across Xcode releases. Detect the
    # actual C++ library features available on the current deployment.
    include(CheckCXXSourceCompiles)
    check_cxx_source_compiles([=[
        #include <thread>
        #include <stop_token>
        int main() {
            std::jthread worker([](std::stop_token) {});
            worker.request_stop();
        }
    ]=] HAP_APPLE_THREADS)
    if(NOT HAP_APPLE_THREADS)
        message(FATAL_ERROR "Select Xcode 26 or newer with C++20 threads. Check xcode-select -p.")
    endif()
    check_cxx_source_compiles([=[
        #include <charconv>
        int main() {
            float x{};
            double y{};
            const char input[] = "1.5";
            return std::from_chars(input, input + 3, x).ec == std::errc{} &&
                   std::from_chars(input, input + 3, y).ec == std::errc{} ? 0 : 1;
        }
    ]=] HAP_FLOAT_FROM_CHARS)
    if(NOT HAP_FLOAT_FROM_CHARS)
        add_compile_definitions(HAP_LOCALE_FLOAT_INPUT=1)
    endif()
    add_compile_options(-ffp-contract=off -fno-fast-math)
    add_link_options(-Wl,-dead_strip)
    return()
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$" OR
       NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_VERSION VERSION_LESS 13)
        message(FATAL_ERROR "Linux builds require native x86-64 and GCC 13 or later.")
    endif()
    # Host tools and the startup guard must run before CPU admission.
    # Per-program ISA choices belong to Hapanta's own machine probe.
    add_compile_options(-ffp-contract=off -fno-fast-math -ffunction-sections -fdata-sections)
    add_link_options(-Wl,--gc-sections)
    return()
endif()

if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
    message(FATAL_ERROR "Use MSVC on Windows x64, Apple Clang on macOS, or GCC on Linux x86-64.")
endif()

# --parallel schedules Visual Studio projects. Inside a large project,
# let MSBuild also schedule individual compilations. Use one shared
# process budget across projects, including precompiled-header builds.
if(CMAKE_GENERATOR MATCHES "^Visual Studio")
    list(PREPEND CMAKE_VS_GLOBALS
        "UseMultiToolTask=true" "EnforceProcessCountAcrossBuilds=true"
        "MultiProcMaxCount=$(MSBuildNodeCount)")
endif()

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
# The generated COFF objects use C linkage for the runtime entry points.
# They can propagate C++ faults. CMake's default /EHsc assumes otherwise.
string(REPLACE "/EHsc" "/EHs" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
add_compile_options(/utf-8 /W4 /WX /fp:strict
    $<$<COMPILE_LANGUAGE:CXX>:/permissive->
    $<$<COMPILE_LANGUAGE:CXX>:/Zc:__cplusplus>
    $<$<COMPILE_LANGUAGE:CXX>:/EHs>)
add_link_options(/INCREMENTAL:NO /STACK:8388608)
