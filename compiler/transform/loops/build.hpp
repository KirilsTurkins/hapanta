#pragma once
#include "ir/loop.hpp"
#include "transform/equations.hpp"

namespace hap::transform::loops {
using namespace equations;
using Type = loop::Element;
using Code = LoopOp;
using Ref = LoopId;

struct QueueProbe;
struct Buffer {
    Ref base = 0, size = 0;
    Type type = Type::integer;
    bool operator==(const Buffer&) const = default;
};

// Operations use signed machine words. Exact arithmetic speculates on a
// successful checked operation, while the original equation owns overflow.
// A buffer is never represented by an integer from the source language.
class Builder {
    friend struct PathSearch;
    LoopPlan plan;
    size_t barrier = 1;
    struct Prelude {
        Ref anchor, begin, end;
    };
    std::vector<Prelude> preludes;
    unsigned port(Input x, Type type, unsigned rank);
    Buffer buffer(unsigned index, Type type);
    Ref put(LoopStep step, bool share = false);

  public:
    const LoopStep& operator[](Ref id) const {
        return plan.code.at(id);
    }
    bool literal(Ref id) const {
        return (*this)[id].op == Code::literal;
    }
    Ref constant(int64_t value) {
        return put({Code::literal, 0, 0, 0, value}, true);
    }
    Ref scalar(Input x, Type type = Type::integer) {
        return put({Code::field, 0, 0, 0, port(std::move(x), type, false)}, true);
    }
    Buffer array(Input x, Type type) {
        return buffer(port(std::move(x), type, true), type);
    }
    Buffer matrix(Input x, Type type) {
        return buffer(port(std::move(x), type, 2), type);
    }
    Buffer space(Type type, unsigned length);
    Buffer space(Type type, Ref length, unsigned scale, unsigned extra = 0, unsigned divisor = 1);
    Ref unary(Code op, Ref a) {
        return put({op, a}, true);
    }
    Ref binary(Code op, Ref a, Ref b);
    Ref observe(Buffer x, Aggregate operation, Buffer other = {}, Buffer third = {}, Buffer storage = {}) {
        if (storage.base) {
            auto port = (*this)[storage.base];
            require(port.op == Code::address && port.value >= loop::port_limit);
            operation.memory = unsigned(port.value) - loop::port_limit;
        }
        auto index = plan.aggregates.size();
        require(operation.valid(x.type));
        plan.aggregates.push_back(std::move(operation));
        return put({Code::aggregate, x.base, other.base, third.base, int64_t(index)});
    }
    Ref span(ByteSpan op, Buffer input, Buffer output, Ref a, Ref b = 0, Ref c = 0);
    Ref gcd_sum(Buffer x, Buffer y) {
        plan.recursive = true;
        return put({Code::gcd_sum, x.base, y.base});
    }
    Ref add(Ref a, Ref b) {
        return binary(Code::add, a, b);
    }
    Ref sub(Ref a, Ref b) {
        return binary(Code::sub, a, b);
    }
    Ref mul(Ref a, Ref b) {
        return binary(Code::mul, a, b);
    }
    Ref cmp(Code op, Ref a, Ref b) {
        return binary(op, a, b);
    }
    Ref choose(Ref test, Ref yes, Ref no) {
        return put({Code::choose, test, yes, no}, true);
    }
    Ref read(Buffer x, Ref position) {
        return put({Code::read, x.base, position}, true);
    }
    void write(Buffer x, Ref position, Ref value) {
        put({Code::write, x.base, position, value});
    }
    Ref local(Ref initial) {
        return put({Code::local, initial});
    }
    Ref snapshot(Ref x) {
        return (*this)[x].op == Code::local ? put({Code::copy, x}) : x;
    }
    void assign(Ref target, Ref value) {
        if (target != value)
            put({Code::assign, target, value});
    }
    void check(Ref test) {
        put({Code::check, test});
    }
    void same(Ref a, Ref b) {
        if (a != b)
            check(cmp(Code::equal, a, b));
    }
    // The type of a branch result is discovered at its first return.
    // Allocate its storage before the branch, in the enclosing scope.
    Ref merge(Ref anchor) {
        require(anchor && ((*this)[anchor].op == Code::when || (*this)[anchor].op == Code::repeat));
        return put({Code::local, constant(0), 0, 0, anchor});
    }
    Ref when(Ref test) {
        return put({Code::when, snapshot(test)});
    }
    void otherwise() {
        put({Code::otherwise});
    }
    void end() {
        put({Code::end});
    }
    Ref range(Ref n) {
        return put({Code::range, snapshot(n)});
    }
    void next() {
        put({Code::next});
    }
    Ref repeat() {
        plan.recursive = true;
        return put({Code::repeat});
    }
    void leave(Ref test) {
        put({Code::leave_if, test});
    }
    void again() {
        put({Code::again});
    }
    void result(Type type, Ref value, std::string name = {});
    void vector_result(Buffer data, Ref count, std::string name = {});
    bool outermost(Ref anchor) const;
    bool outside() const {
        return outermost(unsigned(plan.code.size()));
    }
    std::vector<std::string> parents;
    Ref start_prelude() {
        barrier = plan.code.size();
        return unsigned(barrier);
    }
    void before(Ref anchor, Ref begin) {
        require(begin > anchor && outermost(anchor));
        preludes.push_back({anchor, begin, start_prelude()});
    }
    void table(Buffer data, Ref count, TableFormat format);
    Ref position() const {
        return unsigned(plan.code.size());
    }
    bool immutable(Ref start) const {
        for (auto j = start; j < plan.code.size(); ++j) {
            auto op = plan.code[j].op;
            if (op != Code::address && op != Code::field && op != Code::literal)
                return false;
        }
        return true;
    }
    LoopPlan finish(const QueueProbe* queues = nullptr);
};
LoopPlan reductions(const ProgramGraph& graph, const Scope& scope, Node n);
LoopPlan observations(const ProgramGraph& graph, const Scope& scope);
LoopPlan indexed(const ProgramGraph& graph, const Scope& scope, Node n);
} // namespace hap::transform::loops
