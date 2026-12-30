#include "x64/float.hpp"

namespace hap::x64 {
// The high volatile bank holds virtual spill slots from the bottom
// and recurrence states from the top. Load invariant coefficients into
// the gap once. Memory-folded operands can also use those registers.
void FloatMap::pin_literals() {
    if (!high_states || k.nodes.front().op != ir::Op::right)
        return;
    unsigned next = 16 + plan.spills;
    for (auto id : plan.order) {
        if (next == 32 - plan.unroll)
            break;
        const auto& node = k.nodes[id];
        // A terminal literal still has to write the destination state.
        // Plain exports keep an unused input, so it can be present even
        // when the first graph node is a right argument.
        if (node.op != ir::Op::literal || id == k.result)
            continue;
        if (pins.empty())
            pins.resize(k.nodes.size());
        pins[id] = next;
        if (node.bits)
            load(next, splat(node.bits));
        else
            regop(0x57, 0, next, next, next);
        ++next;
    }
}

// RCX = iteration count, RDX = input, R8 = output, R9 = length.
// RAX indexes the array. R10 is the loop counter of one independent
// group. All loads precede all stores, including when input == output.
void FloatMap::iteration_batch(unsigned lanes, unsigned blocks, bool tail, bool copy_only) {
    const auto step = lanes * blocks;
    compare(tail ? 1u : step);
    const auto skip = branch(0x82);
    if (tail) {
        emit({0x49, 0x87, 0xc9}); // exchange rcx and r9 for the shift count
        low_mask();
        emit({0x49, 0x87, 0xc9});
    }
    const auto outer = bytes.size();
    const auto state = [&](unsigned i) { return high_states ? 31 - i : 5 - i; };
    const unsigned mask = tail ? 0x81u : 0u;
    const bool varies = k.nodes.front().op == ir::Op::right;
    if (varies || copy_only)
        for (unsigned j = 0; j < blocks; ++j)
            memop(0x10, pp(), state(j), 0, mem(2, j * lanes * size()), mask);

    // Arithmetic simplification can leave a pure identity or a
    // constant expression. One step then suffices for any positive count.
    if (!copy_only && k.nodes[k.result].op != ir::Op::right) {
        const bool repeat = varies && repetition == schedule::Repetition::all;
        if (repeat)
            emit({0x49, 0x89, 0xca}); // mov r10,rcx
        const auto inner = bytes.size();
        for (unsigned j = 0; j < blocks; ++j) {
            iteration_state = state(j);
            if (vex && (!plan.spills || evex) && k.result + 1 == k.nodes.size())
                compute(0, mask, iteration_state);
            else
                copy(iteration_state, compute(0, mask));
        }
        iteration_state = 0;
        if (repeat) {
            emit({0x49, 0xff, 0xca}); // dec r10
            resolve(branch(0x85), inner);
        }
    }
    for (unsigned j = 0; j < blocks; ++j)
        memop(0x11, pp(), state(j), 0, mem(8, j * lanes * size()), tail ? 1u : 0u);
    if (!tail) {
        add_index(step);
        decrement(step);
        if (step > 1)
            compare(step);
        resolve(branch(step == 1 ? 0x85 : 0x83), outer);
    }
    here(skip);
}

void FloatMap::run_iteration(Report& report) {
    wide = vex;
    evex = plan.lanes * size() == 64;
    scalar = plan.lanes == 1;
    if (vex)
        report.avx = true;
    if (evex)
        report.avx512f = true;
    if (high_states)
        report.avx512vl = true;
    // The application runtime forwards a zero-step input unchanged.
    // A standalone caller supplies a destination, so copy its bytes
    // without performing even a single arithmetic operation.
    size_t done = 0;
    const bool parity = repetition == schedule::Repetition::parity;
    if (parity || (k.visible && k.nodes[k.result].op != ir::Op::right)) {
        if (parity)
            emit({0xf6, 0xc1, 1}); // test cl,1
        else
            emit({0x48, 0x85, 0xc9}); // test rcx,rcx
        const auto transform = branch(0x85);
        iteration_batch(plan.lanes, 1, false, true);
        if (evex)
            iteration_batch(plan.lanes, 1, true, true);
        else if (plan.lanes > 1) {
            wide = false;
            scalar = true;
            iteration_batch(1, 1, false, true);
            wide = vex;
            scalar = false;
        }
        done = branch(0);
        here(transform);
    }
    pin_literals();
    if (plan.unroll > 1)
        iteration_batch(plan.lanes, plan.unroll);
    if (plan.unroll >= 4)
        iteration_batch(plan.lanes, 2);
    iteration_batch(plan.lanes, 1);
    if (evex)
        iteration_batch(plan.lanes, 1, true);
    else if (plan.lanes > 1) {
        wide = false;
        scalar = true;
        iteration_batch(1, 1);
    }
    if (done)
        here(done);
    clear_high();
}
} // namespace hap::x64
