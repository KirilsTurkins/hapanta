cmake_minimum_required(VERSION 3.24)
include("${CMAKE_CURRENT_LIST_DIR}/InstalledSources.cmake")
file(REAL_PATH "${build_root}" root)
hap_staging_path(tree "${root}" "${destination}" "/(standard/packages|tools/accounts|tools/starters)$")

file(GLOB_RECURSE current LIST_DIRECTORIES false RELATIVE "${source}" "${source}/*")
# A local restore contains other publishers' sources and manifests.
list(FILTER current EXCLUDE REGEX "(^|/)[.]hapanta/")
if(tree MATCHES "/tools/starters$")
    # Backend state is private. Desktop state contains navigation source.
    list(FILTER current EXCLUDE REGEX "^templates/backend/state/")
    set(inputs
        "((catalog|generation)/)?[^/]+[.]hap"
        "templates/[^/]+/(.+[.]hap|README[.]md|resources/app-icon[.]svg)"
        "operations/(accounts[.]json|[.]gitignore|build[.]gitignore)")
    list(JOIN inputs "|" allowed)
    list(FILTER current INCLUDE REGEX "^(${allowed})$")
elseif(tree MATCHES "/tools/accounts$")
    list(FILTER current INCLUDE REGEX "^((package|main|request|tests|workspace)|profile/(package|model|store))[.]hap$")
endif()
file(GLOB_RECURSE installed LIST_DIRECTORIES true RELATIVE "${tree}" "${tree}/*")
hap_begin_staging(inventory "${root}" "${tree}" modules "${current}" "${installed}")
foreach(relative IN LISTS current)
    set(file "${source}/${relative}")
    if(IS_SYMLINK "${file}")
        message(FATAL_ERROR "Unexpected link in project sources: ${relative}")
    endif()
    cmake_path(GET relative PARENT_PATH folder)
    file(MAKE_DIRECTORY "${tree}/${folder}")
    file(COPY_FILE "${file}" "${tree}/${relative}" ONLY_IF_DIFFERENT)
endforeach()
hap_finish_staging("${inventory}" "${tree}" "${current}")
