cmake_minimum_required(VERSION 3.24)
include("${CMAKE_CURRENT_LIST_DIR}/InstalledSources.cmake")
file(REAL_PATH "${build_root}" root)
hap_staging_path(adapters "${root}" "${destination}/standard" "/standard/native/standard$")
cmake_path(GET adapters PARENT_PATH destination)
file(MAKE_DIRECTORY "${adapters}")

# Keep source paths relative to runtime/ for both headers and implementations.
# Different domains can use the same filename.
file(COPY "${source}/" DESTINATION "${destination}"
    PATTERN "tests" EXCLUDE PATTERN "CMakeLists.txt" EXCLUDE PATTERN "README.md" EXCLUDE)

# The source browser needs the native declarations in common/support, but
# the Hapanta generator, its tests and local build outputs belong to the checkout.
if(DEFINED common)
    hap_staging_path(support "${root}" "${destination}/common/support" "/standard/native/common/support$")
    file(COPY "${common}/" DESTINATION "${destination}/common" FILES_MATCHING
        PATTERN "*.cpp" PATTERN "*.hpp" PATTERN "*.def" PATTERN ".hapanta" EXCLUDE)

    # Older builds copied the whole support package. Archive recognizable
    # copies outside the toolchain without touching unrelated local sources.
    file(GLOB previous LIST_DIRECTORIES false "${support}/*.hap" "${support}/*.go" "${support}/go.mod")
    foreach(file IN LISTS previous)
        if(IS_SYMLINK "${file}")
            continue()
        endif()
        cmake_path(GET file FILENAME name)
        if(EXISTS "${common}/support/${name}")
            file(SHA256 "${file}" installed)
            file(SHA256 "${common}/support/${name}" original)
            if(installed STREQUAL original)
                hap_retire_source("${root}" "${file}" support)
            endif()
        else()
            file(READ "${file}" header LIMIT 512)
            if(header MATCHES "//go:embed profiles[.]def" OR header MATCHES "^module [^ \n]+/common/support[\r\n]")
                hap_retire_source("${root}" "${file}" support)
            endif()
        endif()
    endforeach()
endif()

# Move obsolete generated adapters outside the source browser. A flat helper
# without a registration is retired only if an identical source was staged.
file(GLOB installed LIST_DIRECTORIES false RELATIVE "${adapters}"
    "${adapters}/*.cpp" "${adapters}/*/*.cpp")
foreach(relative IN LISTS installed)
    set(file "${adapters}/${relative}")
    cmake_path(GET file PARENT_PATH folder)
    if(EXISTS "${source}/standard/${relative}" OR IS_SYMLINK "${file}" OR IS_SYMLINK "${folder}")
        continue()
    endif()
    file(READ "${file}" content)
    if(content MATCHES "namespace hap::rt::lib" AND content MATCHES "HAP_(STD|RUNNER|GRANT)[(]")
        hap_retire_source("${root}" "${file}" adapters)
    elseif(relative MATCHES "^[A-Za-z0-9_]+[.]cpp$")
        file(GLOB matches LIST_DIRECTORIES false "${source}/standard/*/${relative}")
        file(SHA256 "${file}" previous)
        foreach(candidate IN LISTS matches)
            file(SHA256 "${candidate}" current)
            if(previous STREQUAL current)
                hap_retire_source("${root}" "${file}" adapters)
                break()
            endif()
        endforeach()
    endif()
endforeach()
