include(compiler/tests/app.cmake)

add_test(NAME glyphs COMMAND "$<TARGET_FILE:hapanta>" run tools/publisher/checks/glyphs.hap --grant files=read:.)
add_test(NAME documentation COMMAND "$<TARGET_FILE:hapanta>" run tools/publisher/checks/audit.hap
    --grant files=read:. --grant stdout)
set_tests_properties(glyphs documentation PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}" TIMEOUT 900)

include(library/tests/standard.cmake)
include(compiler/tests/Targets.cmake)
# Exercise the small compiler and the self-compiling launcher in isolated
# per-user directories. Test both desktop launches and managed preparation.
foreach(kind IN ITEMS worker desktop)
    set(package "./tools/launcher")
    if(kind STREQUAL worker)
        set(package "./tools/launcher/internal/compiler")
    endif()
    add_test(NAME "launcher.${kind}"
        COMMAND "${HAP_GO_EXECUTABLE}" test -count=1 -timeout=14m -v "${package}"
            -args -toolchain "$<TARGET_FILE_DIR:hapanta>"
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
endforeach()
add_test(NAME launcher.contracts
    COMMAND "${HAP_GO_EXECUTABLE}" test -count=1 -timeout=5m -v
        ./tools/launcher/internal/bundle ./tools/launcher/internal/platform ./tools/launcher/internal/generation
        ./tools/launcher/internal/progress
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
add_test(NAME launcher.programs
    COMMAND "${HAP_GO_EXECUTABLE}" test -count=1 -timeout=14m -v -run "^TestInstalledPrograms$"
        ./tools/launcher/internal/qualification -args -release-compiler "$<TARGET_FILE:hapanta>"
        -release-verifier "$<TARGET_FILE:hir_tests>"
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
set_tests_properties(launcher.programs PROPERTIES
    FAIL_REGULAR_EXPRESSION "no tests to run;--- SKIP: TestInstalledPrograms")
set_tests_properties(launcher.contracts launcher.worker launcher.desktop launcher.programs PROPERTIES
    LABELS "application;launcher" TIMEOUT 900
    ENVIRONMENT "GOWORK=${PROJECT_SOURCE_DIR}/tools/launcher/go.work;GOPROXY=off;GOTOOLCHAIN=local;CGO_ENABLED=0")
