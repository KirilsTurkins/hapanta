cmake_minimum_required(VERSION 3.24)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION.txt")
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION.txt" hapanta_version)
string(STRIP "${hapanta_version}" hapanta_version)
if(NOT hapanta_version MATCHES "^[1-9][0-9]*$")
    message(FATAL_ERROR "VERSION.txt must contain a positive Hapanta release number")
endif()
project(Hapanta VERSION "${hapanta_version}" LANGUAGES C CXX)

include(cmake/Toolchain.cmake)
include(CTest)

# The IR, object emitter and runtime share function-pointer declarations.
# This include path carries no platform link dependencies.
include_directories("${CMAKE_CURRENT_SOURCE_DIR}/include")
add_library(hap_native INTERFACE)
target_include_directories(hap_native INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
if(WIN32)
    target_link_libraries(hap_native INTERFACE crypt32)
endif()

add_library(hap_shapes STATIC common/shape.cpp)
target_include_directories(hap_shapes PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

include(cmake/StandardCatalog.cmake)
set(HAP_STANDARD_INCLUDE_DIR "${PROJECT_BINARY_DIR}/edition")
hap_standard_catalog("${PROJECT_SOURCE_DIR}/library/packages" "${HAP_STANDARD_INCLUDE_DIR}")
include(compiler/Targets.cmake)

if(WIN32)
    include(cmake/WindowsSDK.cmake)
endif()

include(compiler/Driver.cmake)

include(runtime/Targets.cmake)
include(cmake/Library.cmake)
include(cmake/Edition.cmake)
if(WIN32)
    include(cmake/NativeSupport.cmake)
    include(cmake/Launcher.cmake)
    include(cmake/CompilerBoundaries.cmake)
endif()

# Most translation units are in these five targets. Keep the PCH private
# and limited to stable standard headers. An edit to a Hapanta header
# should rebuild only files that include it.
foreach(target IN ITEMS hap_core backend hap_transform hap_semantics hapanta)
    target_precompile_headers(${target} PRIVATE
        <algorithm> <array> <bit> <charconv> <cstdint> <functional> <limits>
        <map> <memory> <optional> <set> <span> <stdexcept> <string>
        <string_view> <unordered_map> <utility> <variant> <vector>)
endforeach()

include(cmake/Tools.cmake)
if(WIN32)
    if(BUILD_TESTING)
        include(cmake/Testing.cmake)
    endif()
elseif(BUILD_TESTING AND APPLE)
    include(compiler/tests/MacOS.cmake)
elseif(BUILD_TESTING)
    include(compiler/tests/Linux.cmake)
endif()
