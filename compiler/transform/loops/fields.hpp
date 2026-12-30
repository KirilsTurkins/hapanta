#pragma once
#include "transform/loops/forms.hpp"

namespace hap::transform::loops::fields {
using forms::Schema;
using forms::Members;
using Row = std::map<std::string, Ref, std::less<>>;

// Project a typed set of columns or read fields of equal-width byte
// records directly inside a consumer. The row value stays in SSA.
class Projection {
    Builder& emit;
    const ProgramGraph& graph;
    const Scope* reader = nullptr;
    unsigned stride = 0, steps = 0;
    Buffer bytes;
    Members expressions;
    std::map<std::string, Buffer, std::less<>> columns;
    Ref count = 0, base = 0;
    struct Cell {
        Type type;
        Ref value;
        bool varying;
    };
    int64_t offset(Node n, int64_t argument, unsigned depth);
    Cell decode(Node n, int64_t argument, unsigned depth);
    void encoded(Node call, const Scope& scope);

  public:
    Schema schema;
    Projection(Builder& code, const ProgramGraph& program) : emit(code), graph(program) {}
    Ref prepare(Node input, const Scope& root, const Schema& types);
    unsigned width() const {
        return stride;
    }
    Buffer source() const {
        return bytes;
    }
    Ref start() const {
        return base;
    }
    Row read(Ref i);
};
} // namespace hap::transform::loops::fields
