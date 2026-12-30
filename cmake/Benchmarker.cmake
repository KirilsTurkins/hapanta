add_test(NAME benchmarker
    COMMAND "$<TARGET_FILE:hapanta>" test tools/benchmarker/tests
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
add_test(NAME benchmarker.reference
    COMMAND "$<TARGET_FILE:hapanta>" test tools/benchmarker/tests --no-opt
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
add_test(NAME launcher.qualification
    COMMAND "${HAP_GO_EXECUTABLE}" test -count=1 ./tools/launcher/internal/qualification
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
set_tests_properties(launcher.qualification PROPERTIES
    ENVIRONMENT "GOWORK=${PROJECT_SOURCE_DIR}/tools/launcher/go.work;GOPROXY=off;GOTOOLCHAIN=local;CGO_ENABLED=0")
foreach(target IN ITEMS benchmark benchmark_check)
    add_custom_target(${target}
        COMMAND "${CMAKE_COMMAND}" "-Dgo=${HAP_GO_EXECUTABLE}"
            "-Dcompiler=$<TARGET_FILE:hapanta>"
            "-Dtarget=${target}" -P "${PROJECT_SOURCE_DIR}/cmake/RunComparison.cmake"
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}" DEPENDS hapanta USES_TERMINAL VERBATIM)
endforeach()
