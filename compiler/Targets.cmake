# Both lowering and the native backend query the catalog. Keep it
# independent of the front end and of every provider implementation.
add_library(hap_catalog STATIC common/standard.cpp)
target_include_directories(hap_catalog BEFORE PRIVATE "${HAP_STANDARD_INCLUDE_DIR}")
target_include_directories(hap_catalog PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

add_library(hap_ir STATIC compiler/gpu/verify.cpp compiler/ir/debug.cpp compiler/ir/verify.cpp compiler/ir/print.cpp compiler/ir/recurrence.cpp compiler/ir/ordered_edits.cpp
    compiler/ir/statistics.cpp
    compiler/ir/loop.cpp compiler/ir/coverage.cpp)
target_include_directories(hap_ir PUBLIC compiler "${CMAKE_CURRENT_SOURCE_DIR}")

add_library(hap_terms STATIC
    compiler/hir/location.cpp
    compiler/hir/module.cpp
    compiler/hir/terms.cpp
    common/literal.cpp)
target_include_directories(hap_terms PUBLIC compiler "${CMAKE_CURRENT_SOURCE_DIR}")

add_library(hap_syntax STATIC compiler/syntax/source.cpp compiler/syntax/parser.cpp)
target_link_libraries(hap_syntax PUBLIC hap_terms hap_catalog)

# Equation-local recognition runs during lowering. Source queries use
# these rules without linking the whole-program transformation passes.
add_library(hap_specialization STATIC
    compiler/transform/arithmetic.cpp
    compiler/transform/bytes.cpp
    compiler/transform/byte_function.cpp
    compiler/transform/expansion.cpp
    compiler/transform/kernel.cpp
    compiler/transform/literal.cpp
    compiler/transform/records.cpp
    compiler/transform/column_formula.cpp
    compiler/transform/recurrence.cpp
    compiler/transform/window_kernel.cpp)
target_link_libraries(hap_specialization PUBLIC hap_ir hap_terms hap_shapes)

add_library(hap_semantics STATIC
    compiler/semantics/check.cpp
    compiler/semantics/laws.cpp
    compiler/semantics/lower.cpp
    compiler/semantics/passes.cpp
    compiler/semantics/exports.cpp
    compiler/semantics/expression.cpp
    compiler/semantics/device.cpp
    compiler/semantics/device_calls.cpp
    compiler/semantics/inline.cpp
    compiler/semantics/iteration.cpp
    compiler/semantics/verb.cpp)
target_link_libraries(hap_semantics PUBLIC hap_terms hap_shapes hap_ir PRIVATE hap_specialization hap_catalog)

add_library(hap_hir STATIC
    compiler/hir/program.cpp
    compiler/hir/verify.cpp
    compiler/hir/values.cpp)
target_link_libraries(hap_hir PUBLIC hap_terms PRIVATE hap_semantics)

add_library(hap_artifact STATIC)
target_include_directories(hap_artifact PUBLIC compiler "${CMAKE_CURRENT_SOURCE_DIR}")
if(WIN32)
    target_sources(hap_artifact PRIVATE compiler/artifact/bytes.cpp compiler/artifact/trust.cpp)
    target_link_libraries(hap_artifact PRIVATE bcrypt crypt32)
else()
    target_sources(hap_artifact PRIVATE compiler/artifact/bytes_posix.cpp compiler/artifact/trust_posix.cpp)
    target_link_libraries(hap_artifact PRIVATE hap_native)
endif()

add_library(hap_graph STATIC compiler/release/graph.cpp)
target_link_libraries(hap_graph PUBLIC hap_hir hap_artifact)

add_library(hap_publish STATIC compiler/release/project.cpp)
target_link_libraries(hap_publish PUBLIC hap_graph PRIVATE hap_catalog)

add_library(hap_release STATIC compiler/release/file.cpp compiler/release/describe.cpp)
target_link_libraries(hap_release PUBLIC hap_graph PRIVATE hap_edition)
# The driver and the standalone finalizer must agree on both HIR fields.
target_compile_definitions(hap_release PUBLIC
    HAPANTA_VERSION="${PROJECT_VERSION}" HAPANTA_LANGUAGE_REVISION=${PROJECT_VERSION})

add_library(hap_transform STATIC
    compiler/transform/binary.cpp
    compiler/transform/bitmaps.cpp
    compiler/transform/table_lookups.cpp
    compiler/transform/checked.cpp
    compiler/transform/numeric_buffers.cpp
    compiler/transform/text_blocks.cpp
    compiler/transform/text_maps.cpp
    compiler/transform/text_rows.cpp
    compiler/transform/frontier.cpp
    compiler/transform/cyclic_count.cpp
    compiler/transform/modular_sum.cpp
    compiler/transform/product_norm.cpp
    compiler/transform/loops/build.cpp
    compiler/transform/loops/analyze.cpp
    compiler/transform/loops/calls.cpp
    compiler/transform/loops/values.cpp
    compiler/transform/loops/sequences.cpp
    compiler/transform/loops/columns.cpp
    compiler/transform/loops/tables.cpp
    compiler/transform/loops/observations.cpp
    compiler/transform/loops/packed_words.cpp
    compiler/transform/loops/printing.cpp
    compiler/transform/loops/fusion.cpp
    compiler/transform/loops/trace.cpp
    compiler/transform/loops/simplify.cpp
    compiler/transform/loops/indexed.cpp
    compiler/transform/loops/reductions.cpp
    compiler/transform/loops/fields.cpp
    compiler/transform/loops/grouped.cpp
    compiler/transform/loops/joint.cpp
    compiler/transform/loops/queues.cpp
    compiler/transform/loops/service.cpp
    compiler/transform/loops/consumption.cpp
    compiler/transform/loops/render.cpp
    compiler/transform/loops/views.cpp
    compiler/transform/loops/tiles.cpp
    compiler/transform/loops/lines.cpp
    compiler/transform/loops/line_keys.cpp
    compiler/transform/loops/expansion.cpp
    compiler/transform/loops/templates.cpp
    compiler/transform/loops/frames.cpp
    compiler/transform/loops/directory.cpp
    compiler/transform/loops/recovery.cpp
    compiler/transform/loops/streams.cpp
    compiler/transform/loops/layers.cpp
    compiler/transform/loops/routes.cpp
    compiler/transform/loops/paths.cpp
    compiler/transform/loops/bindings.cpp
    compiler/transform/loops/compose.cpp
    compiler/transform/loops/conservation.cpp
    compiler/transform/loops/stages.cpp
    compiler/transform/loops/handoffs.cpp
    compiler/transform/loops/pipeline.cpp
    compiler/transform/loops/filter_pass.cpp
    compiler/transform/loops/versions.cpp
    compiler/transform/loops/expressions.cpp
    compiler/transform/order.cpp
    compiler/transform/statistics.cpp
    compiler/transform/edits/analyze.cpp
    compiler/transform/edits/fold.cpp
    compiler/transform/edits/values.cpp
    compiler/transform/cycles.cpp
    compiler/transform/optimize.cpp
    compiler/transform/requests.cpp
    compiler/transform/prune.cpp
    compiler/transform/regions.cpp
    compiler/transform/outer.cpp
    compiler/transform/ordering.cpp
    compiler/transform/products.cpp
    compiler/transform/ranges.cpp
    compiler/transform/runs.cpp
    compiler/transform/series.cpp
    compiler/transform/selection.cpp
    compiler/transform/storage.cpp
    compiler/transform/structural.cpp
    compiler/transform/window.cpp)
target_link_libraries(hap_transform PUBLIC hap_ir PRIVATE hap_specialization)

add_library(hap_workspace STATIC
    compiler/workspace/bind.cpp
    compiler/workspace/snapshot.cpp
    compiler/workspace/session.cpp
    compiler/workspace/manifest.cpp
    compiler/workspace/tasks.cpp
    compiler/workspace/plan.cpp
    compiler/workspace/pins.cpp
    compiler/workspace/archive.cpp
    compiler/workspace/discover.cpp
    compiler/workspace/dependencies.cpp
    compiler/workspace/project.cpp
    compiler/workspace/catalog.cpp
    compiler/workspace/library.cpp
    compiler/workspace/reachability.cpp
    compiler/workspace/packages.cpp)
target_link_libraries(hap_workspace PUBLIC hap_syntax hap_catalog PRIVATE hap_hir hap_artifact)

add_library(hap_analysis STATIC
    compiler/analysis/document.cpp
    compiler/analysis/language.cpp
    compiler/analysis/index.cpp
    compiler/analysis/declarations.cpp
    compiler/analysis/imports.cpp)
target_link_libraries(hap_analysis PUBLIC hap_workspace hap_shapes PRIVATE hap_semantics)
include(cmake/Glyphs.cmake)
hap_glyph_table(hap_analysis)

add_library(hap_object STATIC compiler/object/image.cpp)
if(WIN32)
    target_sources(hap_object PRIVATE compiler/object/coff.cpp)
elseif(APPLE)
    target_sources(hap_object PRIVATE compiler/object/macho.cpp compiler/object/dwarf_frame.cpp)
else()
    target_sources(hap_object PRIVATE compiler/object/elf.cpp compiler/object/dwarf_frame.cpp)
endif()
target_include_directories(hap_object PUBLIC compiler)

# Target-specific device encoding is reachable from native finalization
# only. HIR publication and checking link just the typed map definitions.
add_library(hap_gpu STATIC
    compiler/gpu/emit.cpp
    compiler/gpu/optimize.cpp
    compiler/gpu/intel/xe_lp.cpp
    compiler/gpu/intel/zebin.cpp
    compiler/gpu/nvidia/cubin.cpp
    compiler/gpu/nvidia/turing.cpp)
target_include_directories(hap_gpu PUBLIC compiler "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(hap_gpu PRIVATE hap_object hap_ir)

add_library(backend STATIC
    compiler/machine/frame.cpp
    compiler/machine/integers.cpp
    compiler/schedule/plan.cpp
    compiler/machine/local.cpp
    compiler/machine/generate.cpp)
if(APPLE AND CMAKE_SYSTEM_PROCESSOR STREQUAL "arm64")
    target_sources(backend PRIVATE
        compiler/arm64/generate.cpp
        compiler/arm64/application.cpp
        compiler/arm64/kernel.cpp)
else()
    target_sources(backend PRIVATE
        compiler/x64/application.cpp
        compiler/x64/device_map.cpp
        compiler/x64/literal_index.cpp
        compiler/x64/methods.cpp
        compiler/x64/continuations.cpp
        compiler/x64/value_plan.cpp
        compiler/x64/value_requests.cpp
        compiler/x64/value_literals.cpp
        compiler/x64/value_literal_records.cpp
        compiler/x64/value_layout.cpp
        compiler/x64/value_registers.cpp
        compiler/x64/value_access.cpp
        compiler/x64/value_byte_matches.cpp
        compiler/x64/value_cases.cpp
        compiler/x64/value_digits.cpp
        compiler/x64/value_digit_checks.cpp
        compiler/x64/value_leaf.cpp
        compiler/x64/value_entry.cpp
        compiler/x64/value_report.cpp
        compiler/x64/value_inline.cpp
        compiler/x64/value_calls.cpp
        compiler/x64/value_groups.cpp
        compiler/x64/value_intervals.cpp
        compiler/x64/value_partitions.cpp
        compiler/x64/value_bytes.cpp
        compiler/x64/value_utf8.cpp
        compiler/x64/value_records.cpp
        compiler/x64/value_search.cpp
        compiler/x64/values.cpp
        compiler/x64/imports.cpp
        compiler/x64/bytes.cpp
        compiler/x64/digits.cpp
        compiler/x64/expansion.cpp
        compiler/x64/axis.cpp
        compiler/x64/checked.cpp
        compiler/x64/extreme.cpp
        compiler/x64/generate.cpp
        compiler/x64/filter.cpp
        compiler/x64/byte_matches.cpp
        compiler/x64/byte_reductions.cpp
        compiler/x64/binary.cpp
        compiler/x64/flow.cpp
        compiler/x64/integer.cpp
        compiler/x64/moments.cpp
        compiler/x64/text_rows.cpp
        compiler/x64/frontier.cpp
        compiler/x64/cyclic_count.cpp
        compiler/x64/ordered_edits.cpp
        compiler/x64/loops/emit.cpp
        compiler/x64/order.cpp
        compiler/x64/statistics.cpp
        compiler/x64/product_norm.cpp
        compiler/x64/exact_line.cpp
        compiler/x64/matrix.cpp
        compiler/x64/narrow.cpp
        compiler/x64/rows.cpp
        compiler/x64/recurrence.cpp
        compiler/x64/word_vectors.cpp
        compiler/x64/stream.cpp
        compiler/x64/iterate.cpp
        compiler/x64/kernel.cpp)
endif()
target_include_directories(backend PUBLIC compiler "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(backend PRIVATE hap_native hap_catalog hap_gpu PUBLIC hap_ir hap_object)

# Both developer builds and the offline worker consume this target.
# No source reader, language server, driver or package resolver here.
add_library(hap_finalize STATIC compiler/pipeline/local.cpp)
target_link_libraries(hap_finalize PUBLIC hap_hir backend PRIVATE hap_semantics hap_transform)

add_library(hap_pipeline STATIC compiler/pipeline/compile.cpp compiler/pipeline/library.cpp)
target_link_libraries(hap_pipeline PUBLIC hap_finalize PRIVATE hap_semantics hap_workspace)
