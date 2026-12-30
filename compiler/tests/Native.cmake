# x64 code generation checks and PE/ELF machine test drivers.
add_executable(invariant_tests
    compiler/tests/invariants.cpp
    compiler/tests/branches.cpp
    compiler/tests/transition_blocks.cpp
    compiler/tests/value_leaves.cpp)
target_link_libraries(invariant_tests PRIVATE backend hap_native)
add_test(NAME invariants COMMAND invariant_tests)

include(compiler/tests/Source.cmake)

add_library(native_validation STATIC compiler/tests/native/differential.cpp $<TARGET_OBJECTS:hap_work>)
target_link_libraries(native_validation PRIVATE hap_native)
target_include_directories(native_validation PRIVATE compiler/tests compiler runtime "${CMAKE_CURRENT_SOURCE_DIR}")
if(WIN32)
    set(native_args "${CMAKE_LINKER}" "${HAP_MSVC_ROOT}/lib/x64"
        "${HAP_SDK_LIB}/um/x64" "${HAP_SDK_LIB}/ucrt/x64")
else()
    set(native_args "${CMAKE_CXX_COMPILER}")
endif()
hap_go_check(machine compiler/tests/machine ${native_args} "$<TARGET_FILE:native_validation>")
hap_go_check(machine_reference compiler/tests/machine ${native_args} "$<TARGET_FILE:native_validation>" --plain)
