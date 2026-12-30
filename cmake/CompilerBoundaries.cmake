# Keep the release readers, publisher and launcher separate from the
# development environment, even through private static library edges.
# Build dependencies (trusted edition and runtime generators) intentionally
# do not count as linked code.
function(hap_compiler_boundary product)
    set(pending "${product}")
    set(seen "")
    while(pending)
        list(POP_FRONT pending node)
        if(node IN_LIST seen)
            continue()
        endif()
        list(APPEND seen "${node}")
        if(NOT TARGET "${node}")
            continue()
        endif()
        foreach(property IN ITEMS LINK_LIBRARIES INTERFACE_LINK_LIBRARIES)
            get_target_property(edges "${node}" "${property}")
            if(edges)
                foreach(edge IN LISTS edges)
                    string(REGEX REPLACE "^[$]<LINK_ONLY:([^>]+)>$" "\\1" edge "${edge}")
                    if(NOT edge IN_LIST ARGN)
                        message(FATAL_ERROR "${product} must not link ${edge} (via ${node})")
                    endif()
                    list(APPEND pending "${edge}")
                endforeach()
            endif()
        endforeach()
    endwhile()
endfunction()

set(checked_graph hap_terms hap_shapes hap_catalog hap_ir hap_specialization
    hap_semantics hap_hir hap_artifact hap_graph bcrypt crypt32)
hap_compiler_boundary(hap_workspace ${checked_graph} hap_syntax)
hap_compiler_boundary(hap_publish ${checked_graph})
hap_compiler_boundary(hap_release ${checked_graph} hap_edition)
hap_compiler_boundary(hapanta_finalize ${checked_graph} hap_edition hap_release
    hap_finalize hap_transform backend hap_gpu hap_native hap_object hap_platform hap_link)
unset(checked_graph)
