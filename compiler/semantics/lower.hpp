#pragma once

#include "ir/program.hpp"
#include "semantics/frontend.hpp"
#include "semantics/binding.hpp"
#include "transform/kernel.hpp"
#include "transform/records.hpp"
#include "common/shape.hpp"

#include <memory>
#include <optional>
#include <set>
#include <unordered_map>

namespace hap::sem {
enum class Mode { build, test, check };
// Internal state. The public semantic entry points construct exactly one
// of admission, observation, validation, testing or local compilation.
struct Options : Selection {
    Mode mode = Mode::build;
    std::map<std::string, std::string> grants;
    std::map<std::string, std::string_view> resources;
    Observer* observer = nullptr;
    Resolution* recording = nullptr;
    const hir::Access* bound = nullptr;
    void launch(Launch values) {
        grants = values.grants;
        resources.insert(values.resources.begin(), values.resources.end());
    }
};
struct Compiler {
    Options options;
    ir::Program program;
    unsigned next_symbol = 0;
    transform::Resolutions resolutions;
    transform::Records records;
    // A form-taking body can supply a guarded call without becoming
    // eligible for scalar substitution or the numeric loop passes.
    std::map<const Stmt*, std::string> form_bodies;
    std::string fresh(std::string_view prefix);
};

// Separate roles for the two valences of an overloaded verb. A form
// parameter consumes a description as a whole value, even in a request.
struct FormInputs {
    bool left{}, right{}, single{};
    bool query(bool dyad, bool a, bool b) const {
        return (a && !left) || (b && !(dyad ? right : single));
    }
    FormInputs merge(FormInputs other) const {
        return {left || other.left, right || other.right, single || other.single};
    }
};
struct Reply {
    std::string type;
    std::optional<Shape> shape;
};
using WidenCases = std::map<std::string, std::string>;
struct Binding {
    ir::Id id{};
    SymbolId origin{};
    std::string type;
    bool form = false;
    bool effect = false;
    bool form_info = false; // element and cell fields carry forms through local bindings
    FormInputs forms;
    std::string primitive;
    std::string fold; // Known unseeded primitive reduction, including a lexical alias
    std::string map;
    std::string expansion;
    size_t byte_table = unknown; // total u8 monad, before kernel deduplication
    std::string pack_tag;        // proven success field of a lossless numeric pack
    bool contract = false;
    std::optional<Shape> shape;
    std::optional<ir::PairFields> integer_pair;
    std::shared_ptr<const transform::NumericFields> numeric_fields;
    std::shared_ptr<const std::vector<ir::StateField>> state_fields;
    std::shared_ptr<const Reply> reply;
    std::shared_ptr<const WidenCases> widenings;
    const Stmt* equation = nullptr;
    E lambda;                       // lexical monadic body, before generic closure conversion
    size_t device_kernel = unknown; // single closed, cell-preserving marked equation
    size_t body_index = unknown;    // single lexical equation, before reachability pruning
    Binding() = default;
    Binding(ir::Id value, std::string type_ = {}, bool form_ = false, bool effect_ = false)
        : id(value), type(std::move(type_)), form(form_), effect(effect_) {}
    ir::Arg arg() const {
        return id ? ir::Arg::value(id) : ir::Arg{};
    }
    bool verb() const {
        return type == "verb";
    }
    explicit operator bool() const {
        return id != 0;
    }
};

const char* primitive(const E& op, bool dyad);
void validate_statements(const Block&, bool top);
using Laws = std::map<const Stmt*, const Stmt*>;
Laws check_laws(const Block&);
void check_result(const Stmt& law, const Binding& expected, const Binding& actual, const Span& at);
void check_arguments(const Stmt&, const Binding&, const Binding&, const Span& at);

class Builder {
    using Id = ir::Id;
    using Arg = ir::Arg;
    Compiler& c;
    Builder* parent = nullptr;
    ir::Function fn;
    std::map<std::string, Binding, std::less<>> bindings;
    // Binding nodes have stable addresses in the lexical map. Checked
    // application reads use the slot index, including through captures.
    std::unordered_map<SymbolId, const Binding*> slots;
    std::map<std::string, Binding, std::less<>> captures;
    std::vector<ir::Instruction> preamble;
    std::map<Id, std::string> pack_calls;
    std::set<std::string> local;
    Laws laws;
    const Stmt* law = nullptr;
    Binding expected;
    std::string self_name;
    SymbolId self_origin{};
    FormInputs self_forms;
    std::set<std::string> extents;
    bool test = false, allow_requests = false;
    unsigned requests = 0;
    std::string module;
    std::map<std::string, std::string, std::less<>> aliases;

    hir::SiteId scope;
    Builder(Builder& enclosing, std::string title, const Span& at);
    void link(hir::Edge kind, const Span& at, SymbolId id = 0);
    SymbolId declare(const std::string& name, const Span& at, Facts facts, SymbolId prior);
    Binding call(std::string target, const Span& at, Arg a = {}, Arg b = {}, Arg data = {});
    Binding with(Binding record, const std::string& name, Binding value, const Span&);
    Binding resources(const Span& at);
    const hir::Access::Read* bound(const E& x) const {
        return c.options.bound ? c.options.bound->lookup(x->at.site) : nullptr;
    }
    void install(const std::string& name, Binding value);
    Binding resolve(const std::string& name, const Span& at, hir::SlotId slot = {});
    Binding get(const hir::Access::Read& read, const Span& at);
    Binding get(const std::string& name, const Span& at);
    bool exists(const std::string& name) const;
    void bind(const std::string& name, Binding value, const Span& at, SymbolId declared = 0);
    void finish(Binding);
    Binding publish(Builder& body, const Span&);
    Binding literal(const E&);
    Binding value(const E&);
    Binding expression_value(const E&);
    std::vector<std::pair<std::string, Binding>> device_inputs;
    bool local_device() const;
    const gpu::Map* device_callee(const E&, gpu::Lane, size_t, const Stmt*) const;
    void attach_device(Binding&, const std::vector<gpu::Map>&, const Span&, const Stmt* = nullptr);
    void place(Binding&, const Stmt&, const Span&, const Stmt* = nullptr);
    Binding region(const E&);
    void remember(const Binding&);
    Binding apply(const E&, Binding a, Binding b, const Span& at, std::string display = {}, bool gpu = false);
    Binding inline_integer(const Binding& function, const Binding& a, const Binding& b, const Span&);
    Binding iteration(const Binding& function, const Binding& amount, const Binding& input, const Span& at);
    Binding modifier(const E&, Binding a, Binding b, const Span& at);
    Binding verb(const E&);
    Binding make_verb(const E&, bool dyad);
    Binding bracket(const E&);
    Binding dimension(Binding f, const E& dim, std::string axis);
    Binding view(const E&);
    Binding parameter(const E&);
    void unpack(const E&, Binding value, bool cell);
    Binding rule(const Stmt&, SymbolId origin);
    void step(const Stmt&, bool last);
    const Stmt* heading = nullptr;
    bool first_point = true;
    void checkpoint(const Stmt&);
    void assertion(const E&);
    void test_case(const Stmt&);
    void block(const Block&);
    void pack_columns();

  public:
    explicit Builder(Compiler&);
    void unit(const hir::Module&, bool entry, const hir::Modules&);
    void complete();
};
} // namespace hap::sem
