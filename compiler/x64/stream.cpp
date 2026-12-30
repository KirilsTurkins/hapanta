#include "x64/float.hpp"

namespace hap::x64 {
void FloatMap::align_output() {
    // At entry RAX is zero. R10 = complete elements in the leading
    // partial output line. The contract permits unaligned input loads.
    emit({0x45, 0x89, 0xc2, 0x41, 0xf7, 0xda, 0x41, 0x83, 0xe2, 0x3f, 0x41, 0xc1, 0xea});
    byte(fp64 ? 3 : 2);
    const auto aligned = branch(0x84);
    if (evex) {
        emit({0x49, 0x87, 0xca}); // xchg rcx, r10
        low_mask();
        emit({0x49, 0x87, 0xca});
        if (hoisted)
            replicate(4, Memory{1, -1, 0, 0, {}});
        const auto src = compute(0, 0x81);
        memop(0x11, pp(), src, 0, mem(8), 1);
        emit({0x4c, 0x89, 0xd0}); // rax = r10
    } else {
        wide = false;
        scalar = true;
        if (hoisted)
            replicate(4, Memory{1, -1, 0, 0, {}});
        const auto head = bytes.size();
        body(0);
        add_index(1);
        emit({0x4c, 0x39, 0xd0});
        resolve(branch(0x82), head);
        scalar = false;
        wide = true;
    }
    emit({0x49, 0x29, 0xc1}); // r9 -= rax
    here(aligned);
}

// Write whole output cache lines without allocating them in the cache.
// Only a fresh output is eligible. Finish any partial cache lines with
// ordinary stores and fence before publishing the result to the caller.
size_t FloatMap::streaming_loop() {
    compare(store_stream);
    auto large_chunk = branch(0x83);
    // A worker can process much less than the shared cache budget.
    // Always check its local span before consulting the whole-job hint.
    compare((256u << 10) / size());
    auto small = branch(0x82);
    emit({0x49, 0x81, 0xfb});
    word(job_stream); // cmp r11, job threshold
    auto cached = branch(0x82);
    here(large_chunk);
    emit({0x49, 0x39, 0xc8}); // r8 == rcx
    auto reuse_left = branch(0x84);
    emit({0x49, 0x39, 0xd0}); // r8 == rdx
    auto reuse_right = branch(0x84);
    emit({0x41, 0xf6, 0xc0});
    byte(size() - 1);
    auto unaligned = branch(0x85);
    align_output();
    if (hoisted)
        replicate(4, Memory{1, -1, 0, 0, {}});
    const auto head = bytes.size();
    const auto step = 4 * plan.lanes;
    // Finish all four loads and computations before issuing the stores.
    // Avoid reloading the same page offset immediately after a write.
    // A broadcast holds register 4 across loop iterations.
    unsigned registers[4]{5, hoisted ? 3u : 4u, hoisted ? 2u : 3u, 0};
    for (unsigned j = 0; j < 4; ++j) {
        const auto result = compute(j * plan.lanes * size());
        if (j == 3)
            registers[j] = result;
        else
            copy(registers[j], result);
    }
    for (unsigned j = 0; j < 4; ++j)
        memop(0x2b, pp(), registers[j], 0, mem(8, j * plan.lanes * size()));
    add_index(step);
    decrement(step);
    compare(step);
    resolve(branch(0x83), head);
    emit({0x0f, 0xae, 0xf8}); // sfence
    const auto final_line = branch(0);
    here(small);
    here(cached);
    here(reuse_left);
    here(reuse_right);
    here(unaligned);
    return final_line;
}

// The producer has no spills and uses only low registers. Hold the
// results in ZMM16..31 until both source streams have been read for
// the entire group. This works unchanged when either input is reused.
void FloatMap::cached_loop() {
    constexpr unsigned packs = 16;
    const unsigned step = packs * plan.lanes;
    // At least 2 KiB were checked before the optional alignment
    // prefix. The first 1 KiB group therefore always fits.
    const auto head = bytes.size();
    for (unsigned j = 0; j < packs; ++j)
        compute(j * 64, 0, 16 + j);
    for (unsigned j = 0; j < packs; ++j)
        store(16 + j, mem(8, j * 64));
    add_index(step);
    decrement(step);
    compare(step);
    resolve(branch(0x83), head);
}

size_t FloatMap::aligned_loop() {
    // At least 2 KiB per buffer. Smaller inputs skip the pointer tests.
    // Use 32-byte accesses when all pointers are aligned for YMM and
    // some would split cache lines for ZMM. No address is rounded.
    emit({0x49, 0x81, 0xf9});
    word(2048 / size());
    const auto small = branch(0x82);
    emit({0x41, 0x89, 0xcb,         // mov r11d,ecx
          0x41, 0x09, 0xd3,         // or  r11d,edx
          0x45, 0x09, 0xc3,         // or  r11d,r8d
          0x41, 0x83, 0xe3, 0x3f}); // and r11d,63
    const auto full = branch(0x84);
    // All three streams may start at the same nonzero offset. Process
    // just enough lanes for the next element to align every pointer.
    // Read a common prefix before the first store, including in-place.
    emit({0x41, 0x89, 0xca, 0x41, 0x31, 0xd2, // r10d = ecx xor edx
          0x44, 0x89, 0xc0, 0x31, 0xc8,       // eax = r8d xor ecx
          0x41, 0x09, 0xc2, 0x31, 0xc0, 0x41, 0xf6, 0xc2, 0x3f});
    const auto mixed = branch(0x85);
    align_output();
    const auto prefix_done = branch(0);
    here(mixed);
    emit({0x41, 0x83, 0xfb, 0x20}); // cmp r11d,32
    const auto other = branch(0x85);
    size_t grouped = 0;
    if (cached_limit) {
        compare(cached_limit);
        grouped = branch(0x86);
    }
    evex = false;
    loop(plan.lanes / 2, 1);
    evex = true;
    const auto tail = branch(0);
    here(other);
    // Mixed offsets with at least one unaligned 32-byte access.
    // Keep the short loop until four whole groups fit.
    size_t mixed_small = 0;
    if (cached_limit) {
        compare(4096 / size());
        mixed_small = branch(0x82);
    }
    here(full);
    here(prefix_done);
    if (cached_limit) {
        compare(cached_limit);
        const auto large = branch(0x87);
        here(grouped);
        cached_loop();
        here(large);
        here(mixed_small);
    }
    here(small);
    return tail;
}

void FloatMap::masked_tail() {
    // R9 holds fewer than one pack. Even a folded memory operand must
    // suppress inactive lanes at the page boundary. K1 covers exactly
    // the remaining outputs. RCX still points at the left input.
    emit({0x4d, 0x85, 0xc9});
    const auto done = branch(0x84);
    emit({0x49, 0x87, 0xc9}); // exchange rcx,r9 for the shift count
    low_mask();
    emit({0x49, 0x87, 0xc9});
    if (hoisted)
        replicate(4, Memory{1, -1, 0, 0, {}});
    const auto src = compute(0, 0x81);
    memop(0x11, pp(), src, 0, mem(8), 1);
    here(done);
}

// Four output packs share five input packs. Each offset is an ordered
// slice of two neighbouring registers. Never read a full extra pack at
// the right edge, even if the final masked store would discard its tail.
void FloatMap::window_packs() {
    const unsigned step = 4 * plan.lanes;
    const unsigned threshold = step + plan.lanes - (k.width - 1);
    compare(threshold);
    const auto skip = branch(0x82);
    load(0, mem(2));
    const auto head = bytes.size();
    for (unsigned j = 0; j < 4; ++j) {
        const auto left = j % 2, right = 1 - left;
        load(right, mem(2, 64 * (j + 1)));
        for (unsigned i = 1; i < k.width; ++i) {
            prefix(1, right, nullptr, 3, fp64, 2, left);
            byte(0x03);
            byte(0xd0 | left);
            byte(i); // valignd or valignq
            regop(0x58, pp(), 3, i == 1 ? left : 3, 2);
        }
        store(3, mem(8, 64 * j));
    }
    add_index(step);
    decrement(step);
    compare(threshold);
    resolve(branch(0x83), head);
    here(skip);
}

} // namespace hap::x64
