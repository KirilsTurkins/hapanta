#pragma once
#include "transform/loops/forms.hpp"
#include <memory>

namespace hap::transform::loops {
Node unique_function(const ProgramGraph& graph, Node n);

namespace composition {
// Analyze each unmodified definition once. Composition can only use a
// complete plan already justified by the individual equation.
struct Library {
    std::map<const Scope*, std::optional<LoopPlan>> plans;
    const LoopPlan& lookup(const ProgramGraph& graph, const Scope& body);
    LoopPlan match(const ProgramGraph& graph, const Scope& body);
};

// Capacity is an upper bound. An output prefix may be shorter, so its
// extent and its allocation are carried separately into every consumer.
struct Bound {
    Ref source = 0;
    uint64_t scale = 0, extra = 0, divisor = 1;
    static Bound fixed(uint64_t n) {
        return {0, 0, n};
    }
    Bound plus(Bound other) const;
    Bound times(const Space& shape) const;
    Buffer allocate(Builder& emit, Type type) const;
};
struct Piece {
    Buffer data;
    Ref count = 0, fill = 0;
    std::string literal;
};
enum class Kind { external, record, scalar, vector, pieces };
struct Value;
using Item = std::shared_ptr<Value>;
struct Value {
    Kind kind;
    Type type = Type::integer;
    Ref ref = 0;
    Buffer data;
    Bound capacity;
    Input source;
    std::map<std::string, Item, std::less<>> fields;
    std::vector<Piece> pieces;
    Item field(std::string_view name) const;
    void append(const Value& x);
};
Item item(Kind kind, Type type = Type::integer, Ref ref = 0);
Item vector(Buffer storage, Ref length, Bound capacity);

struct Chain {
    Library& library;
    const ProgramGraph& graph;
    const Scope& body;
    Builder emit;
    std::map<Ref, Item> values;
    unsigned calls = 0;

    Item evaluate(Node n);
    Item apply(Node call, Item x);
    Item bind(Item x, Type type, unsigned rank);
    void conforms(Node pattern, Item x, unsigned depth = 0);
    Item invoke(const LoopPlan& plan, Item x);
    Item render(const TableFormat& format, const Item& cells, Ref count);
    Item combine(Item x);
    LoopPlan prove();
};
} // namespace composition
} // namespace hap::transform::loops
