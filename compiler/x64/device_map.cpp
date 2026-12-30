#include "x64/generate.hpp"
#include "x64/pack.hpp"
#include "common/device/host.hpp"

#include <algorithm>
#include <array>

namespace hap::x64 {
namespace {
using gpu::Map;
using gpu::Op;
using gpu::Value;
using gpu::Lane;
using gpu::constant;
using gpu::first_result;

// Both processors consume the same verified graph. Keep the original
// instruction order when it fits. Under pressure, visit the larger
// subtree first and load each input on first use. Never change which
// operand is left or right, even for floating-point instructions.
struct Allocation {
    static constexpr size_t capacity = first_result + gpu::max_steps;
    std::array<unsigned, capacity> reg{};
    std::array<Value, capacity> order{};
    unsigned count{};

    bool schedule(const Map& map, bool delayed) {
        count = 0;
        std::array<unsigned, capacity> uses{}, pressure{};
        std::fill_n(pressure.begin(), map.arity, 1u);
        Value next = first_result;
        for (auto step : map.steps) {
            ++uses[step.source];
            const unsigned a = pressure[step.source];
            unsigned b = 0;
            if (step.other != constant) {
                ++uses[step.other];
                b = pressure[step.other];
            }
            pressure[next++] = a == b ? a + 1 : std::max(a, b);
        }
        if (delayed) {
            std::array<bool, capacity> visited{};
            auto emit = [&](auto& recurse, Value id) -> void {
                if (visited[id])
                    return;
                visited[id] = true;
                if (id >= first_result) {
                    auto s = map.steps[id - first_result];
                    if (s.other != constant && pressure[s.other] > pressure[s.source])
                        std::swap(s.source, s.other);
                    recurse(recurse, s.source);
                    if (s.other != constant)
                        recurse(recurse, s.other);
                }
                order[count++] = id;
            };
            emit(emit, static_cast<Value>(next - 1));
        } else {
            for (Value i = 0; i < map.arity; ++i)
                order[count++] = i;
            for (Value i = first_result; i < next; ++i)
                order[count++] = i;
        }
        // Registers 0..4 are volatile on Win64. Reserve 5 for literals.
        std::array<bool, 5> live{};
        // A byte product needs two scratch registers. The other maps
        // can still keep five live values, even with no AVX-512 support.
        if (map.lane == Lane::byte &&
            std::ranges::any_of(map.steps, [](auto s) { return s.op == Op::multiply; }))
            live.back() = true;
        auto consume = [&](Value v) {
            if (v != constant && !--uses[v])
                live[reg[v]] = false;
        };
        for (unsigned i = 0; i < count; ++i) {
            auto id = order[i];
            if (id >= first_result) {
                auto s = map.steps[id - first_result];
                consume(s.source);
                consume(s.other);
            }
            auto it = std::ranges::find(live, false);
            if (it == live.end())
                return false;
            reg[id] = static_cast<unsigned>(it - live.begin());
            *it = true;
        }
        return true;
    }
};

// AVX-512F supplies dword logic and arithmetic. Use AVX2 for byte
// operations and PSHUFB, without assuming AVX-512BW on an F-only host.
unsigned vector_bytes(const Map& map, Target target) {
    if (target.scalar || !target.avx2)
        return 0;
    bool full = target.avx512f;
    for (auto step : map.steps) {
        if (step.op == Op::permute)
            full = false;
        if (map.lane == Lane::byte) {
            if (step.op != Op::bit_xor && step.op != Op::bit_or && step.op != Op::bit_and)
                full = false;
        }
    }
    return full ? 64 : 32;
}

class HostMap final : public Pack {
    const Map& graph;
    const Allocation& plan;
    const unsigned width;
    static constexpr unsigned literal = 5;

    Memory splat(gpu::Step step) {
        obj::Bytes value;
        if (step.op == Op::permute) {
            // Each packed pixel owns its four byte selectors. PSHUFB
            // indexes a separate 16-byte table for each 128-bit lane.
            for (unsigned i = 0; i < width; ++i) {
                unsigned selector = (step.immediate >> (4 * (i % 4))) & 3;
                value.push_back(static_cast<uint8_t>((i & 12) + selector));
            }
        } else if (graph.lane == Lane::byte)
            value.assign(width, static_cast<uint8_t>(step.immediate));
        else
            for (unsigned i = 0; i < width; i += 4)
                obj::put32(value, step.immediate);
        return Memory::constant(image.constant(value, width));
    }

    // AVX2 has a low-word multiply. For a pair of adjacent bytes the
    // low eight product bits depend only on the two low bytes. Compute
    // the high bytes independently first, since dst can alias a or b.
    // The device graph proof has already excluded every u8 overflow.
    void byte_product(unsigned dst, unsigned a, unsigned b) {
        constexpr unsigned high = 4;
        auto upper = [&](unsigned target, unsigned src) {
            regop(0x71, 1, 2, target, src); // vpsrlw
            byte(8);
        };
        upper(high, a);
        // A splat already has the desired factor in every low byte.
        if (b != literal && b != a)
            upper(literal, b);
        regop(0xd5, 1, high, high, b == a ? high : literal);
        regop(0x71, 1, 6, high, high); // vpsllw
        byte(8);
        regop(0xd5, 1, dst, a, b);
        obj::Bytes low(width);
        for (unsigned i = 0; i < width; i += 2)
            low[i] = 0xff;
        memop(0xdb, 1, dst, dst, Memory::constant(image.constant(low, width)));
        regop(0xeb, 1, dst, dst, high);
    }

    void arithmetic(gpu::Step step, unsigned dst) {
        const unsigned a = plan.reg[step.source];
        const unsigned b = step.other == constant ? literal : plan.reg[step.other];
        if (b == literal && step.op != Op::absolute)
            load(literal, splat(step));
        const bool octets = graph.lane == Lane::byte;
        const bool sign = gpu::signed_lane(graph.lane);
        auto map38 = [&](unsigned op, unsigned x, unsigned y) {
            prefix(1, x, nullptr, 2, false, dst, y);
            byte(op);
            byte(0xc0 | (dst << 3) | y);
        };
        switch (step.op) {
        case Op::bit_and:
            return regop(0xdb, 1, dst, a, b);
        case Op::bit_or:
            return regop(0xeb, 1, dst, a, b);
        case Op::bit_xor:
            return regop(0xef, 1, dst, a, b);
        case Op::permute:
            return map38(0x00, a, b);
        case Op::add:
            return regop(octets ? 0xfc : 0xfe, 1, dst, a, b);
        case Op::reverse_subtract:
            return regop(octets ? 0xf8 : 0xfa, 1, dst, b, a);
        case Op::multiply:
            if (octets)
                return byte_product(dst, a, b);
            return map38(0x40, a, b);
        case Op::minimum:
            return octets ? regop(0xda, 1, dst, a, b) : map38(sign ? 0x39 : 0x3b, a, b);
        case Op::maximum:
            return octets ? regop(0xde, 1, dst, a, b) : map38(sign ? 0x3d : 0x3f, a, b);
        case Op::absolute:
            return map38(0x1e, 0, a);
        case Op::fadd:
            return regop(0x58, 0, dst, a, b);
        case Op::fmul:
            return regop(0x59, 0, dst, a, b);
        case Op::freverse_subtract:
            return regop(0x5c, 0, dst, b, a);
        }
        throw std::logic_error("unrecognized host map operation");
    }

  public:
    HostMap(obj::Image& os, const Map& program, const Allocation& allocation, unsigned lanes_bytes)
        : Pack(os), graph(program), plan(allocation), width(lanes_bytes) {
        vex = wide = true;
        evex = width == device::max_vector_bytes;
    }

    void write(const std::string& symbol) {
        start(symbol);
        // Win64: RCX -> inputs, RDX -> output, R8 = byte offset of last
        // complete vector. RAX is the current byte offset. No spills.
        emit({0x31, 0xc0});
        if (graph.arity == 1)
            emit({0x4c, 0x8b, 0x09}); // mov r9,[rcx]
        const auto top = bytes.size();
        for (unsigned i = 0; i < plan.count; ++i) {
            const auto v = plan.order[i];
            const auto dst = plan.reg[v];
            if (v >= first_result)
                arithmetic(graph.steps[v - first_result], dst);
            else if (graph.arity == 1)
                load(dst, {9, 0, 0, 0, {}});
            else {
                const auto disp = static_cast<unsigned>(v * sizeof(device::HostInput));
                emit({0x4c, 0x8b, 0x51});
                byte(disp + 8);           // mov r10,[rcx+mask]
                emit({0x49, 0x21, 0xc2}); // and r10,rax
                emit({0x4c, 0x03, 0x51});
                byte(disp); // add r10,[rcx+data]
                load(dst, {10, -1, 0, 0, {}});
            }
        }
        store(plan.reg[plan.order[plan.count - 1]], {2, 0, 0, 0, {}});
        add_index(width);
        emit({0x4c, 0x39, 0xc0}); // cmp rax,r8
        resolve(branch(0x86), top);
        // The last vector may overlap the previous store. Inputs cannot
        // alias the unpublished destination and the map is pure. End
        // exactly at the last byte, including on an unaligned final row.
        emit({0x48, 0x83, 0xe8});
        byte(width);
        emit({0x4c, 0x39, 0xc0});
        auto done = branch(0x84);
        emit({0x4c, 0x89, 0xc0}); // mov rax,r8
        resolve(branch(0), top);
        here(done);
        clear_high();
        byte(0xc3);
        finish();
    }
};
} // namespace

unsigned emit_host_map(obj::Image& image, const std::string& symbol, const gpu::Map& graph, Target target,
                       Report& report) {
    const auto width = vector_bytes(graph, target);
    if (!width || !gpu::valid(graph))
        return 0;
    Allocation allocation;
    if (!allocation.schedule(graph, false) && !allocation.schedule(graph, true))
        return 0;
    HostMap(image, graph, allocation, width).write(symbol);
    report.avx = report.avx2 = true;
    report.avx512f |= width == 64;
    return width;
}
} // namespace hap::x64
