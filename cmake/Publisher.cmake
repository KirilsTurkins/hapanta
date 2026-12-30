# Exercise the installed font lookup on Windows. The test only writes to
# its private copy of the chapters and can also use a pinned font family.
set(publisher_work "${PROJECT_BINARY_DIR}/Testing/publisher")
configure_file("${PROJECT_SOURCE_DIR}/VERSION.txt" "${publisher_work}/VERSION.txt" COPYONLY)
add_test(NAME documentation.chapters COMMAND "${CMAKE_COMMAND}" -E copy_directory
    "${PROJECT_SOURCE_DIR}/docs/specification" "${publisher_work}/docs/specification")
set_tests_properties(documentation.chapters PROPERTIES FIXTURES_SETUP publisher_chapters)

# The Hapanta builder validates the selected family and pins the resource paths.
set(publisher_grant "")
set(publisher_fonts "")
if(NOT "$ENV{HAPANTA_DOC_FONTS}" STREQUAL "")
    file(REAL_PATH "$ENV{HAPANTA_DOC_FONTS}" publisher_fonts)
    set(publisher_grant --grant "files=read:${publisher_fonts}")
endif()
add_test(NAME documentation.publish COMMAND ${hap_builder} ${publisher_grant}
    -- "$<TARGET_FILE:hapanta>" edition "${publisher_work}" ${publisher_fonts})
set_tests_properties(documentation.publish PROPERTIES FIXTURES_REQUIRED publisher_chapters TIMEOUT 900)
