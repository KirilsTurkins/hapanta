#include "x64/value_partitions.hpp"
#include "x64/value_reads.hpp"
#include "x64/pack.hpp"
#include "common/byte_partition.hpp"
#include "common/byte_query.hpp"
#include "common/value_node.hpp"

#include <algorithm>
#include <array>

namespace hap::x64::value_code {
namespace {
using namespace ir;
using namespace rt::transient;
using K = Arg::Kind;
using Mode = Step::Mode;
using Group = BytePartition;
static_assert(sizeof(Node) * (Group::maximum - 1) <= INT8_MAX);

std::string delimiter_plan(unsigned value) {
    return "$split_delimiter_" + std::to_string(value);
}

constexpr auto rewrite_symbol = "$byte_replacement";
std::string symbol(unsigned count) {
    return "$byte_partition_" + std::to_string(count);
}

// RCX is the next vector start, RDX the final legal start. The
// runtime discards overlapping low lanes of the last masks. One
// unaligned input load serves all selectors. XMM0 through XMM5 are
// volatile under the Windows calling convention.
class Scanner final : public Pack {
    void level(unsigned dst, unsigned i) {
        const Memory source{9, -1, 0, i, {}};
        if (vex) {
            prefix(1, 0, &source, 2, false, dst);
            byte(0x78);
            modrm(dst, source); // vpbroadcastb
        } else {
            prefix(0, 0, &source);
            byte(0xb6);
            modrm(0, source);
            emit({0x69, 0xc0, 1, 1, 1, 1}); // multiply by 0x01010101
            regop(0x6e, 1, dst, 0, 0);
            regop(0x70, 1, dst, 0, dst);
            byte(0);
        }
    }

    void next_block(size_t top, bool splitting = false) {
        emit({0x48, 0x83, 0xc1});
        byte(Group::chunk);
        emit({0x48, 0x39, 0xd1});
        resolve(branch(0x86), top);
        // If the previous vector ended short, make one final pass
        // at the last legal start. The next comparison then succeeds.
        emit({0x48, 0x83, 0xe9});
        byte(Group::chunk);
        emit({0x48, 0x39, 0xd1});
        auto done = branch(0x84);
        emit({0x48, 0x89, 0xd1});
        resolve(branch(0), top);
        here(done);
        if (splitting)
            regop(0xd7, 1, 0, 0, 2); // pmovmskb eax, xmm2 or ymm2
        clear_high();
        byte(0xc3);
        finish();
    }

  public:
    explicit Scanner(obj::Image& os) : Pack(os) {}
    void generate(unsigned count, unsigned width) {
        start(symbol(count));
        wide = vex = width == 32;
        for (unsigned i = 0; i < count; ++i)
            level(i + 1, i);
        const bool splitting = count == 1;
        if (splitting)
            regop(0xef, 1, 2, 2, 2); // pxor xmm2, xmm2
        const auto top = bytes.size();
        // Each output is a full 64-bit lane mask, independent of
        // the host's register width. Partial stores are disjoint.
        for (unsigned offset = 0; offset < Group::chunk; offset += width) {
            memop(0x6f, 2, 0, 0, {1, -1, 0, offset, {}}); // movdqu
            if (splitting)
                regop(0xeb, 1, 2, 2, 0); // por accumulator, input
            for (unsigned i = 0; i < count; ++i) {
                if (!vex)
                    copy(5, 0);
                regop(0x74, 1, 5, 0, i + 1); // pcmpeqb
                regop(0xd7, 1, 0, 0, 5);     // pmovmskb
                if (!vex)
                    byte(0x66);
                emit({0x41, 0x89});
                modrm(0, {8, -1, 0, 8 * i + offset / 8, {}});
            }
        }
        emit({0x49, 0x83, 0xc0});
        byte(8 * count);
        next_block(top, splitting);
    }

    void rewrite(unsigned width) {
        start(rewrite_symbol);
        wide = vex = width == 32;
        level(1, 0);              // delimiter
        level(2, 1);              // delimiter XOR replacement
        emit({0x49, 0x29, 0xc8}); // r8 = output - input
        const auto top = bytes.size();
        for (unsigned offset = 0; offset < Group::chunk; offset += width) {
            memop(0x6f, 2, 0, 0, {1, -1, 0, offset, {}});
            if (!vex)
                copy(3, 0);
            regop(0x74, 1, 3, 0, 1);                     // pcmpeqb
            regop(0xdb, 1, 3, 3, 2);                     // pand
            regop(0xef, 1, 0, 0, 3);                     // pxor
            memop(0x7f, 2, 0, 0, {8, 1, 0, offset, {}}); // movdqu
        }
        next_block(top);
    }
};

struct Searches {
    size_t position;
    Id data;
    unsigned count = 0, typed = 0;
    std::array<size_t, Group::maximum> steps{};
    std::array<uint8_t, Group::maximum> levels{};

    bool include(size_t i, uint8_t level, bool indices) {
        if (count == Group::maximum ||
            std::find(levels.begin(), levels.begin() + count, level) != levels.begin() + count)
            return false;
        typed |= unsigned(indices) << count;
        steps[count] = i;
        levels[count++] = level;
        return true;
    }
    void apply(const Function& fn, Steps& plan) const {
        std::string desc(Group::selectors, '\0');
        desc[Group::count] = static_cast<char>(count);
        desc[Group::typed] = static_cast<char>(typed);
        desc.append(reinterpret_cast<const char*>(levels.data()), count);
        auto& first = plan[position];
        first.helper = "hp_local_partition";
        first.args = {Arg::value(data), Arg::addr(symbol(count)), Arg::str(std::move(desc))};
        for (unsigned j = 1; j < count; ++j) {
            auto& projection = plan[steps[j]];
            projection = Step{};
            projection.mode = Mode::partition;
            projection.args[0] = Arg::value(fn.code[position].result);
            projection.literal = sizeof(Node) * j;
        }
    }
};
} // namespace

unsigned Partitions::group(const Function& fn, Steps& steps) {
    unsigned searches = 0;
    for (auto& step : steps) {
        if (step.helper == "hp_local_replace_text") {
            step.args[5] = width ? Arg::addr(rewrite_symbol) : Arg::imm(0);
            replace = width != 0;
        }
        searches += step.helper == "hp_local_byte_positions" || step.helper == "hp_local_byte_query";
    }
    // A constant one-byte text separator is ASCII. The input may
    // still require full UTF-8 validation. Reuse its high bits from
    // the delimiter search to decide whether that pass is necessary.
    if (width &&
        std::ranges::any_of(steps, [](const Step& step) { return step.helper == "hp_local_split_text"; })) {
        std::vector<uint8_t> characters(fn.values + 1, 0xff);
        for (size_t i = 0; i < steps.size(); ++i) {
            auto& step = steps[i];
            const auto& key = step.args[0];
            if (step.mode != Mode::invoke || step.continuation)
                continue;
            if (step.helper == "hp_local_literal" && key.kind == K::string && key.text.size() == 1 &&
                step.args[2].kind == K::immediate && !step.args[2].bits)
                characters[fn.code[i].result] = static_cast<uint8_t>(key.text.front());
            if (step.helper != "hp_local_split_text" || key.kind != K::value)
                continue;
            const auto value = characters[key.id()];
            if (value < delimiters.size()) {
                step.helper = "hp_local_split_ascii";
                step.args[0] = Arg::addr(delimiter_plan(value));
                delimiters.set(value);
            }
        }
    }
    if (!width || searches < 2)
        return 0;
    std::vector<Word> literals(fn.values + 1);
    auto literal = [&](const Arg& x) {
        return x.kind == K::value ? literals.at(x.id()) : x.kind == K::immediate ? x.bits : Word{0};
    };
    ForwardEdges edges;
    std::vector<Searches> groups;
    // Index the most recent group by its source value. Each group
    // enters and leaves the stack once, including at a merge.
    std::vector<size_t> open, active(fn.values + 1, SIZE_MAX);
    for (size_t i = 0; i < steps.size(); ++i) {
        const auto& op = fn.code[i];
        const auto& step = steps[i];
        if (step.mode == Mode::constant)
            literals.at(op.result) = step.literal;
        const auto before = edges.before(i, op);
        const bool barrier = step.continuation || step.mode == Mode::decline || op.target == "hp_call" ||
                             op.target == "hp_call_now" || op.target == "hp_io_now" ||
                             step.helper == "hp_local_native";
        while (!open.empty() && (barrier || groups[open.back()].position >= before)) {
            active[groups[open.back()].data] = SIZE_MAX;
            open.pop_back();
        }
        if (barrier)
            continue;
        // Only the original single equality query has this contract.
        // Generated compound filters may also use a placeholder zero.
        const bool typed = op.target == "hp_byte_positions" && step.helper == "hp_local_byte_positions";
        if (!typed && (op.target != "hp_byte_query" || step.helper != "hp_local_byte_query"))
            continue;
        const auto& args = step.args;
        if (!op.result || step.mode != Mode::invoke || step.byte_filter || args[1].kind != K::value ||
            args[4].kind != K::immediate || (typed && literal(args[5]) != form_word(rt::Kind::u32)))
            continue;
        const auto q = ByteQuery::read(args[4].bits);
        const auto level = literal(args[0]);
        if (!q.valid() || q.use != ByteUse::positions || q.test != BytePredicate::equal ||
            (level & mask) != byte_tag)
            continue;
        const auto data = args[1].id();
        const auto value = static_cast<uint8_t>(level >> 3);
        auto& current = active.at(data);
        if (current != SIZE_MAX && groups[current].include(i, value, typed))
            continue;
        current = groups.size();
        open.push_back(current);
        groups.push_back({i, data});
        groups.back().include(i, value, typed);
    }
    unsigned selected = 0;
    for (const auto& group : groups)
        if (group.count >= 2) {
            group.apply(fn, steps);
            used |= 1u << group.count;
            selected += group.count;
        }
    return selected;
}

void Partitions::emit(obj::Image& os, Report& report) const {
    if (delimiters.any()) {
        static_assert(sizeof(Group::Text) == 16 && offsetof(Group::Text, delimiter) == 8);
        Scanner(os).generate(1, width);
        auto& bytes = os[obj::Area::data].bytes;
        while (bytes.size() % alignof(Group::Text))
            bytes.push_back(0);
        for (unsigned i = 0; i < delimiters.size(); ++i) {
            if (!delimiters[i])
                continue;
            os.define(delimiter_plan(i), obj::Area::data);
            os.reference(obj::Area::data, symbol(1), obj::Fixup::address64);
            obj::put64(bytes, i);
        }
        if (width == 32)
            report.avx = report.avx2 = true;
        report.details.push_back(symbol(1) + "  ASCII split masks " + (width == 32 ? "AVX2" : "SSE2"));
    }
    if (replace) {
        Scanner(os).rewrite(width);
        if (width == 32)
            report.avx = report.avx2 = true;
        auto& description = report.details.emplace_back(rewrite_symbol);
        description += width == 32 ? "  byte replacement AVX2" : "  byte replacement SSE2";
    }
    for (unsigned n = 2; n <= Group::maximum; ++n) {
        if (!(used & (1u << n)))
            continue;
        Scanner(os).generate(n, width);
        if (width == 32)
            report.avx = report.avx2 = true;
        report.details.push_back(symbol(n) + "  parallel byte searches " + (width == 32 ? "AVX2" : "SSE2"));
    }
}
} // namespace hap::x64::value_code
