#include "ir/loop.hpp"
#include "ir/coverage.hpp"
#include <algorithm>
#include <set>

namespace hap::ir {
bool LoopPlan::dyad() const {
    return std::ranges::any_of(inputs, [](auto& p) { return p.source.base == 2; });
}
uint64_t LoopPlan::layout() const {
    return inputs.size() | (work.size() << 8) | (outputs.size() << 16) | (uint64_t(recursive) << 24) |
           (uint64_t(format.columns) << 32);
}
std::string LoopPlan::storage() const {
    std::string encoded;
    auto written = written_prefixes(*this);
    for (auto mem : work) {
        bool limited = mem.minimum || mem.maximum != UINT32_MAX;
        encoded += char(unsigned(mem.type) | (written & 1 ? 64u : 0u) | (limited ? 128u : 0u));
        written >>= 1;
        encoded += char(mem.port);
        encoded += char(mem.scale);
        for (unsigned j = 0; j < 4; ++j)
            encoded += char(mem.constant >> (j * 8));
        for (unsigned j = 0; j < 4; ++j)
            encoded += char(mem.divisor >> (j * 8));
        if (limited)
            for (auto bound : {mem.minimum, mem.maximum})
                for (unsigned j = 0; j < 4; ++j)
                    encoded += char(bound >> (j * 8));
    }
    return encoded;
}
std::string LoopPlan::metadata() const {
    std::string encoded;
    for (auto& x : inputs) {
        encoded += x.source.encode();
        encoded += char(unsigned(x.type) | (x.rank << 6));
    }
    encoded += storage();
    for (auto& x : outputs) {
        encoded += char(unsigned(x.type) | (x.space != loop::port_limit ? 0x80u : 0u) |
                        (!x.parents.empty() ? 0x40u : 0u));
        if (!x.parents.empty()) {
            encoded += char(x.parents.size());
            for (auto& segment : x.parents) {
                encoded += segment;
                encoded += '\0';
            }
        }
        encoded += x.name;
        encoded += '\0';
        if (x.space != loop::port_limit)
            encoded += char(inputs.size() + x.space);
    }
    if (format.columns) {
        encoded += char(inputs.size() + format.space);
        encoded += char(format.bytes);
        for (auto s : {&format.prefix, &format.between, &format.separator, &format.suffix}) {
            encoded += *s;
            encoded += '\0';
        }
    }
    return encoded;
}
bool LoopPlan::valid() const {
    using enum LoopOp;
    const auto ports = inputs.size() + work.size();
    if (inputs.empty() || ports > loop::port_limit || outputs.empty() ||
        outputs.size() > loop::result_limit || code.size() < 3 || code.size() > 8192 ||
        code.front() != LoopStep{empty} || code.back().op != publish)
        return false;
    for (auto& x : inputs)
        if (!x.source.valid() || x.type > loop::Element::f64 || x.rank > 2 ||
            (x.type == loop::Element::f64 && x.rank != 1))
            return false;
    for (auto p : work)
        if (p.type > loop::Element::flag || p.scale > 255 || p.port >= inputs.size() || !p.divisor ||
            p.minimum > p.maximum)
            return false;
    if (format.columns) {
        if (format.columns > 64 || format.space >= work.size() ||
            work[format.space].type != loop::Element::integer || outputs.size() != 1 ||
            outputs[0].type != loop::Element::integer || !outputs[0].name.empty())
            return false;
        for (auto s : {&format.prefix, &format.between, &format.separator, &format.suffix})
            if (s->size() > 4096 || s->find('\0') != s->npos)
                return false;
    }
    std::set<std::vector<std::string>> names, records;
    std::set<unsigned> returned;
    for (auto& x : outputs) {
        if (x.space != loop::port_limit && (format.columns || x.space >= work.size() ||
                                            work[x.space].type != x.type || !returned.insert(x.space).second))
            return false;
        if (x.type > loop::Element::flag || x.name.find('\0') != x.name.npos ||
            (x.name.empty() && (outputs.size() != 1 || !x.parents.empty())) || x.parents.size() > 16)
            return false;
        std::vector<std::string> path;
        for (auto& key : x.parents) {
            if (key.empty() || key.find('\0') != key.npos)
                return false;
            path.push_back(key);
            if (names.contains(path))
                return false;
            records.insert(path);
        }
        path.push_back(x.name);
        if (records.contains(path) || !names.insert(path).second)
            return false;
    }

    // Lexical scopes give a simple dominance proof. In particular
    // neither sibling arm may read a temporary belonging to the other.
    enum class Value { none, scalar, pointer };
    std::vector<Value> kind(code.size());
    std::vector<unsigned> owner(code.size());
    std::vector<bool> open(code.size());
    std::vector<unsigned> blocks{0};
    // An index or a bucket set may have a narrower internal layout.
    // It must start from a fresh zeroed allocation, execute at most
    // once and never have a second observer of the backing words.
    std::array<unsigned, loop::port_limit> observations{};
    std::set<unsigned> private_work;
    open[0] = true;
    unsigned published = 0;
    auto valid = [&](unsigned i, Value t = Value::scalar) {
        return i < code.size() && kind[i] == t && open[owner[i]];
    };
    for (unsigned i = 1; i < code.size(); ++i) {
        auto v = code[i];
        auto a = v.a, b = v.b, c = v.c;
        if (a >= i || b >= i || c >= i || v.op == empty || v.op > publish || blocks.size() > 96 ||
            (published && v.op != publish))
            return false;
        for (auto operand : {a, b, c})
            if (kind[operand] == Value::pointer)
                ++observations[unsigned(code[operand].value)];
        Value type = Value::scalar;
        switch (v.op) {
        case literal:
            break;
        case field:
        case address: {
            if (v.value < 0 || uint64_t(v.value) >= ports)
                return false;
            if (v.op == address) {
                if (uint64_t(v.value) < inputs.size() && !inputs[size_t(v.value)].rank)
                    return false;
                type = Value::pointer;
            }
            break;
        }
        case span: {
            if (uint64_t(v.value) >= spans.size())
                return false;
            const auto& s = spans[size_t(v.value)];
            auto bytes = [&](unsigned port) { return port < ports && element(port) == loop::Element::u8; };
            if (!s.valid() || !valid(a) || (s.arguments() >= 2 ? !valid(b) : bool(b)) ||
                (s.arguments() >= 3 ? !valid(c) : bool(c)))
                return false;
            if (s.reads() && !bytes(s.src))
                return false;
            if (s.writes() && (!bytes(s.dst) || s.dst < inputs.size()))
                return false;
            if (s.kind == ByteSpan::Kind::compare && !bytes(s.dst))
                return false;
            break;
        }
        case aggregate: {
            if (!valid(a, Value::pointer) || uint64_t(v.value) >= aggregates.size())
                return false;
            using Kind = Aggregate::Kind;
            using Type = loop::Element;
            const auto& q = aggregates[size_t(v.value)];
            if (q.uses_memory()) {
                if (q.memory >= work.size())
                    return false;
                ++observations[inputs.size() + q.memory];
            }
            if (q.kind == Kind::reindexed || q.kind == Kind::grouped_max) {
                if (blocks.size() != 1 || returned.contains(q.memory))
                    return false;
                private_work.insert(q.memory);
            }
            auto first = unsigned(code[a].value);
            if (!q.valid(element(first)))
                return false;
            auto pointer = [&](unsigned id, Type type) {
                return valid(id, Value::pointer) && element(unsigned(code[id].value)) == type;
            };
            auto matrix = [&](unsigned id) {
                return pointer(id, Type::i32) && uint64_t(code[id].value) < inputs.size() &&
                       inputs[size_t(code[id].value)].rank == 2;
            };
            if (q.kind == Kind::block_mean &&
                (!pointer(b, Type::u8) || !pointer(c, Type::integer) ||
                 uint64_t(code[b].value) < inputs.size() || uint64_t(code[c].value) < inputs.size() ||
                 code[a].value == code[b].value))
                return false;
            if (q.kind == Kind::transpose && !matrix(a))
                return false;
            auto scratch = [&](Type type) { return q.memory < work.size() && work[q.memory].type == type; };
            auto input = [&](unsigned id) {
                return pointer(id, Type::i32) && uint64_t(code[id].value) < inputs.size() &&
                       inputs[size_t(code[id].value)].rank == 1;
            };
            if (q.kind == Kind::queues) {
                if (first >= inputs.size() || inputs[first].rank != 1 || !scratch(Type::i64) ||
                    !pointer(b, Type::i64) || uint64_t(code[b].value) < inputs.size() ||
                    code[b].value == int64_t(inputs.size() + q.memory) || blocks.size() != 1 || !recursive)
                    return false;
                auto& state = work[size_t(code[b].value) - inputs.size()];
                auto& links = work[q.memory];
                if (state.constant != Queues::words * q.fifo.groups || state.scale || state.minimum ||
                    state.maximum != UINT32_MAX || links.constant || links.scale != 1 ||
                    links.port != first || links.divisor != q.fifo.stride || links.minimum ||
                    links.maximum != UINT32_MAX)
                    return false;
            }
            if (q.kind == Kind::joint &&
                (first >= inputs.size() || inputs[first].rank != 1 || !scratch(Type::i64) ||
                 work[q.memory].constant < q.groups.cells() || work[q.memory].scale ||
                 work[q.memory].minimum || work[q.memory].maximum != UINT32_MAX || blocks.size() != 1))
                return false;
            if (q.kind == Kind::ranked) {
                if (!input(a) || (q.base && !input(b)) || !pointer(c, Type::i32) ||
                    uint64_t(code[c].value) < inputs.size() || !scratch(Type::i32) ||
                    code[c].value == int64_t(inputs.size() + q.memory))
                    return false;
            }
            if (q.kind == Kind::permuted || q.kind == Kind::reindexed || q.kind == Kind::key_ranges ||
                q.kind == Kind::grouped_max) {
                auto element = q.kind == Kind::permuted      ? Type::u8
                               : q.kind == Kind::grouped_max ? Type::i64
                                                             : Type::i32;
                if (!input(a) || !input(b) || !scratch(element))
                    return false;
                if ((q.kind == Kind::reindexed || q.kind == Kind::key_ranges) && !input(c))
                    return false;
            }
            if (q.kind == Kind::indexed && !pointer(b, Type::i32))
                return false;
            if (q.kind == Kind::integral_product && !pointer(b, Type::f64))
                return false;
            if (q.kind == Kind::marks && first < inputs.size())
                return false;
            if (q.kind == Kind::shifts &&
                (!pointer(b, Type::i32) || !pointer(c, Type::i32) || uint64_t(code[c].value) < inputs.size()))
                return false;
            if (q.kind == Kind::neighbors && (!matrix(a) || !matrix(b) || !pointer(c, Type::i32) ||
                                              q.memory >= work.size() || work[q.memory].type != Type::i32))
                return false;
            break;
        }
        case successor:
            if (!valid(a, Value::pointer) || uint64_t(code[a].value) >= inputs.size() ||
                inputs[size_t(code[a].value)].type != loop::Element::i32 || !valid(b) || !valid(c) ||
                uint64_t(v.value) >= work.size() || work[size_t(v.value)].type != loop::Element::u8)
                return false;
            break;
        case gcd_sum:
            if (!valid(a, Value::pointer) || !valid(b, Value::pointer) ||
                element(unsigned(code[a].value)) != loop::Element::i32 ||
                element(unsigned(code[b].value)) != loop::Element::i32 || !recursive)
                return false;
            break;
        case read:
        case write:
            if (!valid(a, Value::pointer) || !valid(b))
                return false;
            if (v.op == write) {
                if (!valid(c) || uint64_t(code[a].value) < inputs.size())
                    return false;
                type = Value::none;
            }
            break;
        case local:
        case copy:
        case narrow32:
        case narrow8:
            if (!valid(a))
                return false;
            break;
        case assign:
            if (!valid(a) || !valid(b) || code[a].op != local)
                return false;
            type = Value::none;
            break;
        case choose:
            if (!valid(a) || !valid(b) || !valid(c))
                return false;
            break;
        case check:
            if (!valid(a))
                return false;
            type = Value::none;
            break;
        case when:
        case range:
        case repeat:
            if (v.op != repeat && (!valid(a) || code[a].op == local))
                return false;
            if (v.op == repeat && !recursive)
                return false;
            blocks.push_back(i);
            open[i] = true;
            type = v.op == range ? Value::scalar : Value::none;
            break;
        case leave_if:
            if (!valid(a) || std::ranges::none_of(blocks, [&](auto n) { return code[n].op == repeat; }))
                return false;
            type = Value::none;
            break;
        case next:
        case otherwise:
        case end:
        case again: {
            auto prior = blocks.back();
            auto op = code[prior].op;
            if ((v.op == next && op != range) || (v.op == otherwise && op != when) ||
                (v.op == end && op != when && op != otherwise) || (v.op == again && op != repeat))
                return false;
            open[prior] = false;
            blocks.pop_back();
            if (v.op == otherwise) {
                blocks.push_back(i);
                open[i] = true;
            }
            type = Value::none;
            break;
        }
        case publish:
            if (!valid(a) || blocks.size() != 1 || v.value != published++)
                return false;
            type = Value::none;
            break;
        default:
            if (!valid(a) || !valid(b))
                return false;
            break;
        }
        owner[i] = blocks.back();
        kind[i] = type;
    }
    for (auto mem : private_work)
        if (observations[inputs.size() + mem] != 1)
            return false;
    return blocks.size() == 1 && published == outputs.size();
}
} // namespace hap::ir
