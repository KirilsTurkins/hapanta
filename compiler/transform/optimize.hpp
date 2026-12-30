#pragma once

#include "ir/program.hpp"
#include "ir/kernel_support.hpp"

namespace hap::transform {
void arithmetic(ir::Kernel&, bool simplify);
void outer_products(ir::Program& program);
void windows(ir::Program& program);
void checked_folds(ir::Program& program);
void checked_chains(ir::Program& program);
void integer_products(ir::Program& program);
void gram_matrices(ir::Program& program);
void structural(ir::Program& program);
void block_shapes(ir::Program& program);
void binary_layouts(ir::Program& program);
void selection(ir::Program& program);
void segments(ir::Program& program);
void table_lookups(ir::Program& program);
void ordering(ir::Program& program);
void bounded_reads(ir::Program& program);
void ranges(ir::Program& program);
void series(ir::Program& program);
void runs(ir::Program& program);
void regions(ir::Program& program, ir::KernelSupport kernels);
void prune(ir::Program& program);
void numeric_buffers(ir::Program& program);
void exact_measures(ir::Program& program);
void text_blocks(ir::Program& program);
void text_maps(ir::Program& program);
bool opens_text(const ir::Function& body);
void text_rows(ir::Program& program);
void frontiers(ir::Program& program);
void cyclic_counts(ir::Program& program);
void modular_sums(ir::Program& program);
void product_norms(ir::Program& program);
void statistics_pass(ir::Program& program);
void order_queries(ir::Program& program);
void native_loops(ir::Program& program);
void ordered_edits(ir::Program& program);
void cycles(ir::Program& program);
void scalar_branches(ir::Function& fn);
void storage(ir::Function&, ir::Program&, bool release_arrays);
void optimize(ir::Program&, bool release_arrays, bool hardware_avx2, ir::KernelSupport kernels = {});
} // namespace hap::transform
