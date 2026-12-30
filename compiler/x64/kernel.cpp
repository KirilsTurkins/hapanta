#include "x64/float.hpp"

namespace hap::x64 {
using ir::Op;

Memory FloatMap::splat(uint64_t bits) {
    auto [it, fresh] = constants.try_emplace(bits);
    if (fresh) {
        obj::Bytes data;
        while (data.size() < (plan.lanes * size() == 64 ? 64u : 32u)) {
            if (fp64)
                obj::put64(data, bits);
            else
                obj::put32(data, static_cast<uint32_t>(bits));
        }
        it->second = image.constant(data, data.size());
    }
    return Memory::constant(it->second);
}

Memory FloatMap::source(const ir::Term& n, unsigned delta) {
    if (n.op == Op::literal)
        return splat(n.bits);
    return mem(n.op == Op::left    ? 1
               : n.op == Op::third ? 10
                                   : 2,
               delta + static_cast<unsigned>(n.bits) * size());
}

// The full-width loop has sixteen additional volatile ZMM registers.
// Map virtual spill slots into that bank where the ABI allows it.
// Axis and extreme reductions still use a VEX or scalar remainder.
// A masked ZMM map can use the high registers through the last cell.
unsigned FloatMap::physical(unsigned place) const {
    return evex && place >= 4 ? 16u + (place - 4u) : place;
}

unsigned FloatMap::read(unsigned id, unsigned scratch) {
    if (pinned(id))
        return pinned(id);
    if (iteration_state && (!plan.spills || evex) && k.nodes[id].op == Op::right)
        return iteration_state;
    if (hoisted && k.nodes[id].op == Op::left)
        return 4;
    if (stationary && k.nodes[id].op == Op::left)
        return 20;
    if (stationary && k.nodes[id].op == Op::right)
        return stationary;
    const auto place = plan.locations[id].id;
    if (place < 0)
        throw std::logic_error("unallocated floating operand");
    if (place < 4 || evex)
        return physical(static_cast<unsigned>(place));
    load(scratch, Memory::stack(32u * (place - 4)));
    return scratch;
}

bool FloatMap::pairwise() const {
    return k.algorithm == ir::Algorithm::tree;
}
bool FloatMap::reduce() const {
    return k.algorithm == ir::Algorithm::sum || k.algorithm == ir::Algorithm::dot;
}

void FloatMap::collect(unsigned src, bool first) {
    const auto pack = wide;
    const auto one = scalar;
    const unsigned high = src == 4 ? 3 : 4;
    if (wide) {
        prefix(1, 0, nullptr, 3);
        byte(0x19);
        byte(0xc0 | (src << 3) | high);
        byte(1); // vextractf128
    }
    wide = false;
    scalar = true;
    if (first)
        copy(5, src);
    else {
        if (plan.spills)
            load(5, Memory::stack(plan.spills * 32));
        for (unsigned half = 0; half < (pack ? 2u : 1u); ++half) {
            unsigned r = half ? high : src;
            for (unsigned i = 0; i < (one ? 1u : 16u / size()); ++i) {
                if (i) {
                    regop(0x73, 1, 3, r, r);
                    byte(size()); // psrldq, next ordered lane
                }
                regop(0x58, pp(), 5, 5, r);
            }
        }
    }
    if (plan.spills)
        store(5, Memory::stack(plan.spills * 32));
    wide = pack;
    scalar = one;
}

// The FMA3 destination is also an input. Pick the permutation
// matching the register that died, or materialize one fresh copy.
// The final operand may be a spill. This bounds scratch use at two
// registers even when all three inputs were spilled.
void FloatMap::fused(const ir::Term& n, unsigned dst, unsigned mask) {
    const auto owns = [&](unsigned t) {
        const auto place = static_cast<unsigned>(plan.locations[t].id);
        return (evex || place < 4) && physical(place) == dst;
    };
    const bool accumulate = owns(n.c);
    const bool swap = !accumulate && owns(n.b);
    const auto first = accumulate ? n.c : swap ? n.b : n.a;
    const auto other = accumulate || swap ? n.a : n.b;
    const auto last = accumulate ? n.b : n.c;
    copy(dst, read(first, dst));
    const auto src = read(other, 5);
    const auto place = plan.locations[last].id;
    const auto op = (accumulate ? 0xb8u : 0xa8u) + unsigned(scalar);
    if (!evex && place >= 4) {
        const auto m = Memory::stack(32u * (place - 4));
        prefix(1, src, &m, 2, fp64, dst);
        byte(op);
        modrm(dst, m);
    } else {
        const auto rm = physical(static_cast<unsigned>(place));
        prefix(1, src, nullptr, 2, fp64, dst, rm, mask);
        byte(op);
        byte(0xc0 | ((dst & 7) << 3) | (rm & 7));
    }
}

void FloatMap::third_input() {
    // Win64 places argument five after the return address and four
    // register home slots. R10 is free between tree carry operations.
    emit({0x4c, 0x8b, 0x94, 0x24});
    word(third_offset);
}

unsigned FloatMap::compute(unsigned delta, unsigned mask, std::optional<unsigned> output) {
    if (third_offset && pairwise() && !delta)
        third_input();
    for (auto i : plan.order) {
        if (plan.locations[i].memory || pinned(i))
            continue;
        const auto& n = k.nodes[i];
        const unsigned id = static_cast<unsigned>(plan.locations[i].id);
        // A grouped store can direct the last operation straight into
        // a separate register without changing any input allocation.
        const auto dst = output && i == k.result ? *output : evex || id < 4 ? physical(id) : 4u;
        if (stationary && n.op <= Op::right)
            continue;
        if (iteration_state && n.op == Op::right) {
            // A spilled graph needs both scratch registers. Move its
            // initial state into the first normal allocation before
            // either scratch register can be overwritten.
            if (plan.spills && !evex)
                copy(dst, iteration_state);
            continue;
        }
        if (k.uniform(n.op)) {
            if (hoisted && n.op == Op::left)
                continue;
            replicate(dst, Memory{n.op == Op::left ? 1u : 10u, -1, 0, 0, {}});
        } else if (n.op == Op::literal && !n.bits)
            regop(0x57, 0, dst, dst, dst);
        else if (n.op <= Op::literal)
            memop(0x10, pp(), dst, 0, source(n, delta), mask);
        else if (n.op == Op::fma)
            fused(n, dst, mask);
        else {
            const auto a = read(n.a, 4);
            if (n.op == Op::root) {
                regop(0x51, pp(), dst, scalar ? a : 0, a, mask);
            } else if (n.op == Op::floor_float || n.op == Op::ceil_float) {
                // VROUND and VRNDSCALE have the same opcode and zero
                // scale here. Select direction independently of MXCSR.
                prefix(1, scalar ? a : 0, nullptr, 3, false, dst, a, mask);
                byte(8 + unsigned(fp64) + 2 * unsigned(scalar));
                byte(0xc0 | ((dst & 7) << 3) | (a & 7));
                byte(n.op == Op::floor_float ? 9 : 10);
            } else if (n.op == Op::shift_left || n.op == Op::shift_right) {
                regop(fp64 ? 0x73 : 0x72, 1, n.op == Op::shift_left ? 6 : 2, dst, a, mask);
                byte(unsigned(n.bits));
            } else if (n.op >= Op::mask_eq && n.op <= Op::mask_le) {
                const auto b = n.a == n.b ? a : read(n.b, 5);
                if (!vex)
                    copy(dst, a);
                // The unordered case is true for ≠ alone. AVX-512 compares
                // write k2, retaining k1 for the tail of the entire map.
                regop(0xc2, pp(), evex ? 2 : dst, a, b, mask & 7u);
                byte(n.op == Op::mask_eq ? 0 : n.op == Op::mask_ne ? 4 : n.op == Op::mask_lt ? 1 : 2);
                if (evex) {
                    // VPTERNLOGD/Q under {k2}{z} expands a predicate even
                    // on AVX-512F machines without AVX-512DQ.
                    prefix(1, dst, nullptr, 3, fp64, dst, dst, 0x82);
                    byte(0x25);
                    byte(0xc0 | ((dst & 7) << 3) | (dst & 7));
                    byte(0xff);
                }
            } else if (n.op == Op::merge_bits || n.op == Op::mask_and || n.op == Op::mask_andnot) {
                if (!vex)
                    copy(dst, a);
                const auto op = n.op == Op::merge_bits ? (evex ? 0xeb : 0x56)
                                : n.op == Op::mask_and ? (evex ? 0xdb : 0x54)
                                                       : (evex ? 0xdf : 0x55);
                regop(op, evex ? 1 : 0, dst, a, read(n.b, 5), mask);
            } else if (n.op == Op::neg || n.op == Op::abs) {
                const uint64_t sign = uint64_t{1} << (size() * 8 - 1);
                const bool neg = n.op == Op::neg;
                if (!vex)
                    copy(dst, a);
                memop(neg ? 0x57 : 0x54, 0, dst, a, splat(neg ? sign : sign - 1), mask);
            } else {
                unsigned op = 0;
                switch (n.op) {
                case Op::add:
                    op = 0x58;
                    break;
                case Op::sub:
                    op = 0x5c;
                    break;
                case Op::mul:
                    op = 0x59;
                    break;
                case Op::div:
                    op = 0x5e;
                    break;
                case Op::min_second:
                    op = 0x5d;
                    break;
                case Op::max_second:
                    op = 0x5f;
                    break;
                default:
                    throw std::logic_error("invalid map term");
                }
                if (!vex)
                    copy(dst, a);
                if (stationary && k.nodes[n.b].op == Op::right)
                    regop(op, pp(), dst, a, stationary, mask);
                else if (plan.locations[n.b].memory && !pinned(n.b))
                    memop(op, pp(), dst, a, source(k.nodes[n.b], delta), mask);
                else
                    regop(op, pp(), dst, a, n.a == n.b ? a : read(n.b, 5), mask);
            }
        }
        if (!evex && id >= 4)
            store(dst, Memory::stack(32 * (id - 4)));
    }
    return output ? *output : read(k.result, 4);
}

void FloatMap::body(unsigned delta, bool first) {
    auto r = compute(delta);
    if (reduce())
        collect(r, first);
    else
        store(r, mem(8, delta));
}

void FloatMap::loop(unsigned lanes, unsigned blocks) {
    const unsigned step = lanes * blocks;
    compare(step);
    const auto skip = branch(0x82);
    // Keep the scalar live outside the loop. Never read a zero-length
    // input, even when the caller supplied a null pointer.
    if (hoisted)
        replicate(4, Memory{1, -1, 0, 0, {}});
    const auto head = bytes.size();
    for (unsigned i = 0; i < blocks; ++i)
        body(i * lanes * size());
    add_index(step);
    decrement(step);
    if (step > 1)
        compare(step);
    resolve(branch(step == 1 ? 0x85 : 0x83), head);
    here(skip);
}

FloatMap::FloatMap(obj::Image& os, const ir::Kernel& kernel, Target target)
    : Tree(os), k(kernel), plan(schedule::floats(k, target.avx, target.scalar)) {
    fp64 = k.type == ir::Element::f64;
    hoisted = k.broadcast && k.algorithm == ir::Algorithm::map && !plan.spills && !k.needs_fma();
    vex = plan.vex;
    if (k.algorithm == ir::Algorithm::iterate) {
        repetition = schedule::repetition(k);
        if (vex && target.avx512f && (!plan.spills || (target.avx512vl && plan.spills <= 12))) {
            plan.lanes *= 2;
            high_states = target.avx512vl;
        }
        // Keep the recurrent values separate from the temporary
        // registers allocated for one evaluation of the expression.
        if (high_states)
            plan.unroll = k.nodes.size() <= 10 && plan.spills <= 8 ? 8u : 4u;
        else if (plan.spills)
            plan.unroll = 1;
        else {
            plan.unroll = 4;
            for (auto loc : plan.locations)
                if (loc.id >= 2)
                    plan.unroll = std::min(plan.unroll, 5u - static_cast<unsigned>(loc.id));
        }
    } else if (pairwise()) {
        plan.unroll = vex && !plan.spills ? (fp64 ? 2 : 4) : 1;
        if (vex && target.avx512f && !plan.spills)
            plan.lanes *= 2;
        large_tree = plan.lanes * size() == 64 && target.avx512vl && k.nodes.size() <= 10;
        if (large_tree)
            tree_stream = schedule::tree_stream_threshold(k, size(), target.l3_bytes);
    } else if (vex && target.avx512f && !reduce() &&
               (!plan.spills || (target.avx512vl && plan.spills <= 16))) {
        plan.lanes *= 2;
        if (plan.spills && k.nodes.size() <= 20)
            plan.unroll = 2;
    }
    alignment_choice = plan.lanes * size() == 64 && !plan.spills && schedule::prefer_aligned_packs(k);
    if (alignment_choice && target.avx512vl && k.result + 1 == k.nodes.size() &&
        k.nodes.back().op > Op::literal)
        cached_limit = schedule::cached_map_limit(size(), target.l1_data_bytes);
    store_stream = schedule::store_threshold(k, plan, size(), target.l3_bytes);
    if (store_stream) {
        // Allow for subsequent reads by the same workers. Even for a
        // binary map, keep the output cached until the full result and
        // one more array together exceed 125% of the shared cache.
        job_stream = std::max(store_stream, static_cast<unsigned>(5ull * target.l3_bytes / (8 * size())));
    }
    if (k.extreme()) {
        const auto& value = k.nodes[k.result];
        const bool magnitude = value.op == Op::abs || (value.op == Op::mul && value.a == value.b);
        unsigned_peak = magnitude && k.algorithm == ir::Algorithm::maximum &&
                        (plan.lanes * size() == 64 || (plan.vex && target.avx2 && !fp64));
        if (plan.spills)
            plan.unroll = 1;
        for (auto loc : plan.locations)
            if (loc.id >= 2 && plan.unroll > 2)
                plan.unroll = 2;
    }
    if (axis()) {
        cache_outer = k.algorithm == ir::Algorithm::outer_sum && plan.lanes * size() == 64 &&
                      target.avx512vl && !plan.spills;
        row_threshold =
            schedule::axis(plan.lanes, size(), target.l2_bytes, k.algorithm == ir::Algorithm::axis_sum);
        if (plan.lanes == 1 && k.nodes.size() <= 8)
            plan.unroll = 4;
        if (plan.spills)
            plan.unroll = 1;
        // Allocate accumulators from 5 downwards, temporaries from
        // 0 upwards. A two-register producer leaves four free packs.
        for (auto loc : plan.locations)
            if (loc.id >= 2 && plan.unroll > 2)
                plan.unroll = 2;
    }
}

void FloatMap::write(Report& report) {
    const auto begin = start(k.symbol, k.visible);
    // Private maps take a fifth argument, the logical output count of
    // the whole job. Preserve the four-argument object ABI. Its companion
    // entry supplies the same count from the caller's fifth argument.
    if (store_stream) {
        if (k.visible)
            emit({0x45, 0x31, 0xdb}); // direct call, no extra extent hint
        else
            emit({0x4c, 0x8b, 0x5c, 0x24, 0x28}); // r11 = [rsp+40]
    }
    const auto whole_job = bytes.size();
    if (k.needs_fma())
        report.fma = true;
    if (k.needs_avx2())
        report.avx2 = true;
    const bool masked_map = (k.algorithm == ir::Algorithm::map || k.algorithm == ir::Algorithm::window ||
                             k.algorithm == ir::Algorithm::iterate) &&
                            plan.lanes * size() == 64;
    const auto spills = masked_map ? 0u : plan.spills;
    // Streaming kernels keep the job extent in R11. Only spill-free
    // maps qualify, so a call to __chkstk can never clobber that input.
    if (spills > (INT32_MAX - 600u) / 32u)
        throw std::runtime_error(k.symbol + " frame exceeds x64 displacements");
    const auto frame = pairwise() ? spills * 32 + 520
                       : spills   ? spills * 32 + (axis() || k.extreme() ? 40 : 8)
                                  : 0;

    if (frame)
        adjust(frame, true);
    const auto prolog = static_cast<uint8_t>(bytes.size() - begin);
    emit({0x31, 0xc0}); // rax = first logical index
    if (k.third != ir::Third::none) {
        third_offset = frame + 40;
        if (!pairwise())
            third_input();
    }
    if (pairwise()) {
        if (vex)
            report.avx = true;
        if (plan.lanes * size() == 64)
            report.avx512f = true;
        if (large_tree)
            report.avx512vl = true;
        tree_sum(plan.spills * 32, plan.lanes, plan.unroll, large_tree, tree_stream,
                 [&](unsigned d) { return compute(d); });
        clear_high();
    } else if (k.extreme())
        run_extreme(report);
    else if (axis())
        run_axis(frame, report);
    else if (k.algorithm == ir::Algorithm::iterate)
        run_iteration(report);
    else
        run_map(report);
    if (frame)
        adjust(frame, false);
    byte(0xc3);
    finish();
    if (frame)
        image.frame(k.symbol, bytes.size() - begin, prolog, frame);
    if (k.visible && (k.algorithm == ir::Algorithm::map || k.algorithm == ir::Algorithm::window)) {
        // A leaf tail jump into the unmodified prologue also works for
        // narrower targets or graphs that cannot stream their output.
        image.define("hp_partition_" + k.symbol, obj::Area::text, true, true);
        if (store_stream)
            emit({0x4c, 0x8b, 0x5c, 0x24, 0x28});
        resolve(branch(0), whole_job);
        finish();
    }
    report.details.push_back(
        k.symbol + "  " + (fp64 ? "f64" : "f32") +
        (k.algorithm == ir::Algorithm::axis_sum      ? " ordered axis sum"
         : k.algorithm == ir::Algorithm::axis_scan   ? " ordered axis scan"
         : k.algorithm == ir::Algorithm::outer_sum   ? " ordered outer sum"
         : k.algorithm == ir::Algorithm::sliding_sum ? " dynamic moving sum"
         : k.algorithm == ir::Algorithm::iterate     ? " register iteration"
         : k.algorithm == ir::Algorithm::minimum     ? " fused minimum"
         : k.algorithm == ir::Algorithm::maximum     ? " fused maximum"
         : pairwise()                                ? " fused pairwise sum"
         : reduce()                                  ? " fused ordered sum"
         : k.algorithm == ir::Algorithm::window      ? " moving sum"
                                                     : " map") +
        (k.third == ir::Third::none     ? ""
         : k.third == ir::Third::scalar ? " three inputs, two scalars"
                                        : " three inputs") +
        (hoisted       ? " hoisted scalar"
         : k.broadcast ? " scalar broadcast"
                       : "") +
        (dual_axis() ? " row-stream if columns>=" + std::to_string(row_threshold.columns) +
                           " elements>=" + std::to_string(row_threshold.elements)
                     : "") +
        (cache_outer ? " cached table factors" : "") +
        (large_tree ? (fp64 ? " register tree=64" : " register tree=256") : "") +
        (tree_stream ? " short groups if elements>=" + std::to_string(tree_stream) : "") +
        (alignment_choice ? " alignment-aware" : "") +
        (cached_limit ? " 16 cached packs if elements<=" + std::to_string(cached_limit) : "") +
        (store_stream ? " streaming stores if elements>=" + std::to_string(store_stream) +
                            " or job>=" + std::to_string(job_stream)
                      : "") +
        (masked_map ? " masked tail" : "") + (unsigned_peak ? " unsigned peak" : "") +
        (k.needs_fma() ? " explicit FMA" : "") +
        (k.needs_avx2() ? " floating rounds or fields" : "") +
        (k.simplified ? " simplified=" + std::to_string(k.simplified) : "") +
        (repetition == schedule::Repetition::once     ? " at most one step"
         : repetition == schedule::Repetition::parity ? " step parity"
                                                      : "") +
        (!pins.empty() ? " hoisted constants" : "") +
        (plan.saved_spills ? " saved-spills=" + std::to_string(plan.saved_spills) : "") +
        "  lanes=" + std::to_string(plan.lanes) + " unroll=" + std::to_string(plan.unroll) +
        " nodes=" + std::to_string(k.nodes.size()) + " reused=" + std::to_string(k.eliminated) +
        (spills && plan.lanes * size() == 64 ? " spills=0 tail-spills=" : " spills=") +
        std::to_string(spills) + " bytes=" + std::to_string(bytes.size() - begin));
}

void FloatMap::run_map(Report& report) {
    size_t short_window = 0, empty = 0;
    if (k.algorithm == ir::Algorithm::window) {
        compare(k.width);
        short_window = branch(0x82);
        if (k.width > 1)
            decrement(k.width - 1);
    }
    if (reduce()) {
        regop(0x57, 0, 5, 5, 5);
        emit({0x4d, 0x85, 0xc9});
        empty = branch(0x84);
        scalar = true;
        body(0, true);
        add_index(1);
        decrement(1);
        scalar = false;
    }
    if (plan.lanes > 1) {
        wide = vex;
        evex = plan.lanes * size() == 64;
        if (vex)
            report.avx = true;
        if (evex) {
            report.avx512f = true;
            if (plan.spills || cached_limit)
                report.avx512vl = true;
        }
        const auto streamed = store_stream ? streaming_loop() : 0;
        if (evex && k.algorithm == ir::Algorithm::window && k.width >= 2 && k.width <= 4)
            window_packs();
        const auto residual = alignment_choice ? aligned_loop() : 0;
        if (plan.unroll > 1)
            loop(plan.lanes, plan.unroll);
        if (streamed)
            here(streamed);
        loop(plan.lanes, 1);
        if (residual)
            here(residual);
    }
    if (evex)
        masked_tail();
    else {
        wide = false;
        scalar = true;
        loop(1, 1);
    }
    if (reduce()) {
        here(empty);
        store(5, Memory{8, -1, 0, 0, {}});
    }
    clear_high();
    if (short_window)
        here(short_window);
}

void emit_kernel(obj::Image& image, const ir::Kernel& k, Target target, Report& report) {
    if (k.algorithm == ir::Algorithm::swap_bytes)
        return emit_swap_bytes(image, k, target, report);
    if (k.type == ir::Element::u8)
        return emit_byte_matches(image, k, target, report);
    if (k.needs_avx2() && (!target.avx2 || target.scalar))
        throw std::runtime_error(k.symbol + " needs AVX2 for export on this profile");
    if (k.needs_fma() && (!target.fma || !target.avx || target.scalar))
        throw std::runtime_error(k.symbol + " needs hardware FMA for export on this profile");
    if (k.algorithm == ir::Algorithm::filter || k.algorithm == ir::Algorithm::count ||
        k.algorithm == ir::Algorithm::matches)
        return emit_filter(image, k, target, report);
    if (k.algorithm == ir::Algorithm::checked_sum || k.algorithm == ir::Algorithm::checked_scan)
        return emit_checked_fold(image, k, target, report);
    if (k.algorithm == ir::Algorithm::bounded_matrix)
        return emit_matrix(image, k, target, report);
    if (k.type == ir::Element::i32)
        return emit_integer(image, k, target, report);
    if (k.algorithm == ir::Algorithm::row_sum || k.algorithm == ir::Algorithm::weighted_rows)
        return emit_rows(image, k, target, report);
    if (k.algorithm == ir::Algorithm::matrix)
        return emit_matrix(image, k, target, report);
    FloatMap(image, k, target).write(report);
}
} // namespace hap::x64
