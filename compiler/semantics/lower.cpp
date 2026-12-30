#include "semantics/lower.hpp"
#include "common/launch.hpp"
#include "semantics/packing.hpp"
#include "semantics/forward.hpp"
#include "common/literal.hpp"
#include "transform/bytes.hpp"
#include "transform/literal.hpp"
#include "transform/recurrence.hpp"

#include <algorithm>
#include <utility>

namespace hap::sem {
using ir::Action;
namespace {
// Match the complete lowered equation. Preparing an index may access
// only the immutable capture, and must leave the original failure site.
const ir::Instruction* captured_index(const ir::Function& body) {
    const auto& code = body.code;
    if (code.size() != 3 || code[0].target != "hp_field" || code[0].args[0].id() != 1 ||
        code[2].action != Action::finish || code[2].args[0].id() != code[1].result)
        return nullptr;
    const auto& query = code[1];
    if (query.target != "hp_lookup" && query.target != "hp_member")
        return nullptr;
    const auto side = query.target == "hp_member" ? 1 : 0;
    return query.args[side].id() == code[0].result && query.args[1 - side].id() == 3 ? &query : nullptr;
}

// A return can jump back to the current equation set. A recursive
// request must also be performed in this exact return position.
// Delayed requests and postconditions keep their normal call frames.
unsigned tail_calls(ir::Function& fn, bool effect) {
    using ir::Arg;
    auto& code = fn.code;
    auto self = std::find_if(code.begin(), code.end(), [](auto& op) { return op.target == "hp_self"; });
    if (self == code.end())
        return 0;
    const auto target = self->result;
    std::vector<unsigned> uses(fn.values + 1);
    for (auto& op : code)
        for (auto& arg : op.args)
            if (arg.kind == Arg::Kind::value)
                ++uses[arg.id()];
    unsigned count = 0;
    for (size_t i = 0; i + 1 < code.size(); ++i) {
        auto& op = code[i];
        if (op.target != "hp_call" || op.args[0].id() != target || uses[op.result] != 1)
            continue;
        auto& after = code[i + 1];
        if (effect) {
            if (i + 2 >= code.size() || after.target != "hp_perform" || after.args[1].id() != op.result ||
                uses[after.result] != 1 || code[i + 2].action != Action::finish ||
                code[i + 2].args[0].id() != after.result)
                continue;
            op.args[4] = after.args[3];
            op.result = after.result;
            code.erase(code.begin() + static_cast<ptrdiff_t>(i + 1));
        } else {
            if (after.action != Action::finish || after.args[0].id() != op.result)
                continue;
            op.args[4] = Arg::imm(0);
        }
        op.target = "hp_recur";
        ++count;
    }
    return count;
}
} // namespace
std::string Compiler::fresh(std::string_view prefix) {
    return "$" + std::string(prefix) + "_" + std::to_string(next_symbol++);
}
Builder::Builder(Compiler& compiler) : c(compiler) {
    fn.symbol = "hapanta_entry";
    fn.title = "entry";
    fn.visible = true;
    allow_requests = true;
}
Builder::Builder(Builder& enclosing, std::string title, const Span& at)
    : c(enclosing.c), parent(&enclosing), module(enclosing.module), aliases(enclosing.aliases),
      scope(at.site) {
    fn.symbol = c.fresh("body");
    fn.title = std::move(title);
}
Binding Builder::call(std::string target, const Span& at, Arg a, Arg b, Arg data) {
    const auto id = ++fn.values;
    fn.code.push_back({Action::call,
                       id,
                       "hp_" + target,
                       {std::move(a), std::move(b), std::move(data), Arg::str(at.location())}});
    return Binding{id};
}
Binding Builder::with(Binding rec, const std::string& field, Binding data, const Span& at) {
    return call("with", at, rec.arg(), data.arg(), Arg::str(field));
}
bool Builder::exists(const std::string& name) const {
    return bindings.contains(name) || (!self_name.empty() && name == self_name) ||
           (parent && parent->exists(name));
}
void Builder::link(hir::Edge kind, const Span& at, SymbolId id) {
    if (auto* record = c.options.recording)
        record->bindings.links.push_back({kind, at.site, scope, {id}});
}
SymbolId Builder::declare(const std::string& name, const Span& at, Facts facts, SymbolId prior) {
    if (auto* observer = c.options.observer)
        return observer->declare(name, at, facts, prior);
    if (auto* record = c.options.recording) {
        const auto id = prior ? prior : ++record->bindings.slots;
        record->access.declare(at.site, {id}, name);
        link(hir::Edge::declare, at, id);
        return id;
    }
    if (c.options.bound) {
        const auto id = c.options.bound->declaration(at.site, name);
        if (prior && prior != id.value)
            throw std::logic_error("checked overload group changed during lowering");
        return id.value;
    }
    return 0;
}
Binding Builder::get(const hir::Access::Read& read, const Span& at) {
    return resolve(c.options.bound->key(read), at, read.target);
}
Binding Builder::get(const std::string& name, const Span& at) {
    auto result = resolve(name, at);
    link(hir::Edge::read, at, result.origin);
    if (c.options.recording)
        c.options.recording->access.record(at.site, {result.origin}, name);
    if (result.origin && c.options.observer)
        c.options.observer->read(result.origin, at);
    return result;
}

void Builder::install(const std::string& name, Binding value) {
    auto [it, inserted] = bindings.try_emplace(name, std::move(value));
    if (!inserted) {
        if (c.options.bound)
            slots.erase(it->second.origin);
        it->second = std::move(value);
    }
    if (c.options.bound && it->second.origin)
        slots.insert_or_assign(it->second.origin, &it->second);
}

// Capturing a binding can recurse through several builders. Only
// the initiating expression constitutes a read in the source.
Binding Builder::resolve(const std::string& name, const Span& at, hir::SlotId slot) {
    if (slot.value) {
        if (const auto it = slots.find(slot.value); it != slots.end())
            return *it->second;
    } else if (const auto it = bindings.find(name); it != bindings.end())
        return it->second;
    if (slot.value ? slot.value == self_origin : (!self_name.empty() && name == self_name)) {
        const auto id = ++fn.values;
        preamble.push_back({Action::call, id, "hp_self", {Arg{}, Arg{}, Arg{}, Arg::str(at.location())}});
        Binding self{id, "verb", false, allow_requests};
        self.forms = self_forms;
        self.origin = self_origin;
        link(hir::Edge::self, at, self_origin);
        install(name, self);
        return self;
    }
    if (!parent)
        fail(at, "unbound name " + name);
    auto v = parent->resolve(name, at, slot);
    captures.emplace(name, v);
    link(hir::Edge::capture, at, v.origin);
    // Captures are loaded on entry, even when their first use is in a guard.
    v.id = ++fn.values;
    preamble.push_back(
        {Action::call, v.id, "hp_field", {Arg::value(1), Arg{}, Arg::str(name), Arg::str(at.location())}});
    remember(v);
    install(name, v);
    return v;
}
void Builder::bind(const std::string& name, Binding value, const Span& at, SymbolId declared) {
    if (name == "_")
        return;
    if (builtin_form(name) || name == "true" || name == "false")
        fail(at, "reserved name " + name);
    if (!local.insert(name).second)
        fail(at, "duplicate binding " + name);
    // A name introduced by an alias has its own identity, even when
    // both variables share an SSA value. Equations reserve theirs before
    // checking the body so self references share the overload group.
    const Facts facts{value.type, value.shape ? &*value.shape : nullptr, value.form, value.effect};
    value.origin = declared ? declared : declare(name, at, facts, 0);
    remember(value);
    install(name, std::move(value));
}
void Builder::finish(Binding answer) {
    if (heading && heading->gpu && (answer.type == "request" || answer.effect))
        fail(heading->at, "a GPU equation cannot return a request");
    if (law)
        check_result(*law, expected, answer, law->at);
    fn.code.push_back({Action::finish, 0, {}, {answer.arg()}});
}
void Builder::checkpoint(const Stmt& statement) {
    if (!c.options.debug || module.starts_with("$std/") || module.starts_with("$internal/"))
        return;
    const auto at =
        statement.kind == Statement::equation ? statement.at.with_position(statement.value_at) : statement.at;
    Binding values;
    for (const auto& name : local)
        values = with(values, name, bindings.at(name), at);
    debug::Location owner{};
    if (heading)
        owner = {heading->name_at.line, heading->name_at.utf16_column};
    c.program.debug.emit(fn, values.arg(),
                         {at.file,
                          fn.title,
                          module,
                          fn.symbol,
                          {at.line, at.utf16_column},
                          {statement.end.line, statement.end.utf16_column},
                          owner,
                          heading && first_point});
    first_point = false;
}
Binding Builder::publish(Builder& body, const Span& at) {
    body.pack_columns();
    // A direct call may have been fully inlined after resolving its verb.
    // Keep only environment reads that still feed the body, including
    // arguments used to construct nested closures.
    if (!body.captures.empty()) {
        std::vector<bool> used(body.fn.values + 1);
        for (const auto& op : body.fn.code)
            for (const auto& arg : op.args)
                if (arg.kind == Arg::Kind::value)
                    used.at(arg.id()) = true;
        std::erase_if(body.preamble, [&](const auto& load) {
            if (load.target != "hp_field" || used.at(load.result))
                return false;
            body.captures.erase(load.args[2].text);
            return true;
        });
    }
    Binding env;
    // Private names are absent from published HIR. Allocate slots in
    // first-read order, the identical order used by the entry loads.
    // Sorting by a debug spelling would change offsets and register
    // allocation after projection, even for an alpha-renamed program.
    for (const auto& load : body.preamble) {
        if (load.target != "hp_field")
            continue;
        const auto& key = load.args[2].text;
        env = with(env, key, body.captures.at(key), at);
    }
    body.fn.code.insert(body.fn.code.begin(), body.preamble.begin(), body.preamble.end());
    c.program.functions.push_back(std::move(body.fn));
    return env;
}

Binding Builder::parameter(const E& x) {
    if (calls(x, "∷")) {
        if (!x->args[1] || x->args[1]->kind != Syntax::name)
            fail(x->at, "expected a parameter name");
        auto t = value(x->args[2]);
        if (!t.form && !t.type.empty())
            fail(x->at, "expected a cell form");
        return t;
    }
    if (x->kind == Syntax::record) {
        Binding fields;
        for (size_t i = 0; i < x->args.size(); ++i)
            fields = with(fields, x->labels[i], parameter(x->args[i]), x->at);
        return fields ? fields : call("unit", x->at);
    }
    if (x->kind == Syntax::residual || (x->kind == Syntax::name && x->text != "true" && x->text != "false"))
        return call("any", x->at);
    if (x->kind == Syntax::number || x->kind == Syntax::text || x->kind == Syntax::character ||
        x->kind == Syntax::name)
        return literal(x);
    fail(x->at, "unsupported pattern");
}
void Builder::unpack(const E& p, Binding input, bool cell) {
    if (p->kind == Syntax::form_parameter) {
        input.form = true;
        bind(p->text, input, p->at);
    } else if (cell || calls(p, "∷")) {
        const auto& spec = p->args[2];
        const auto& base = spec->kind == Syntax::bracket ? spec->args[0] : spec;
        if (builtin_form(base->text))
            input.type = base->text;
        if (!input.shape && builtin_form(base->text) && spec->kind != Syntax::bracket)
            input.shape = Shape{};
        bind(p->args[1]->text, input, p->args[1]->at);
    } else if (p->kind == Syntax::name || p->kind == Syntax::residual) {
        if (p->text != "true" && p->text != "false") {
            if (p->verb)
                input.type = "verb";
            bind(p->text, input, p->at);
        }
    } else if (p->kind == Syntax::record) {
        for (size_t i = 0; i < p->labels.size(); ++i) {
            auto f = call("field", p->at, input.arg(), {}, Arg::str(p->labels[i]));
            unpack(p->args[i], f, false);
        }
    }
}

static ScalarCell scalar_cell(const Binding& spec) {
    if (!spec.form || !spec.shape || !spec.shape->empty())
        return ScalarCell::unsupported;
    if (spec.type == "ℤ")
        return ScalarCell::integer;
    if (spec.type == "u8")
        return ScalarCell::byte;
    if (spec.type == "i64")
        return ScalarCell::fixed;
    if (spec.type == "flag")
        return ScalarCell::flag;
    return ScalarCell::unsupported;
}

Binding Builder::rule(const Stmt& s, SymbolId origin) {
    Builder child(*this, s.name, s.at);
    child.allow_requests = s.effect;
    child.fn.request = s.effect;
    child.self_name = s.name;
    child.self_origin = origin;
    child.heading = &s;
    const bool left_form = s.left && s.left->kind == Syntax::form_parameter;
    const bool right_form = s.right->kind == Syntax::form_parameter;
    child.self_forms = {left_form, bool(s.left) && right_form, !s.left && right_form};
    Binding signature, right, left_pattern;
    const bool direct = c.options.optimize && !s.effect && !left_form && !right_form && !laws.contains(&s) &&
                        s.right->kind != Syntax::residual && (!s.left || s.left->kind != Syntax::residual);
    auto param = [&](const E& p, bool left) {
        if (!p)
            return;
        const bool descriptor = p->kind == Syntax::form_parameter;
        auto spec = descriptor ? call("any", p->at) : parameter(p);
        if (!left)
            right = spec;
        const bool typed = calls(p, "∷");
        if (direct) {
            if (left)
                left_pattern = spec;
        } else {
            signature = with(signature, left ? "left" : "right", spec, p->at);
            if (typed)
                signature = with(signature, left ? "lcell" : "rcell", spec, p->at);
            if (descriptor)
                signature = with(signature, left ? "lform" : "rform", spec, p->at);
            if (p->kind == Syntax::residual)
                signature = with(signature, "residual", spec, p->at);
        }
        Binding input(left ? 2 : 3);
        if (typed) {
            input.type = spec.type;
            input.shape = spec.shape;
            if (input.shape)
                for (size_t i = 0; i < input.shape->size(); ++i) {
                    const auto& variable = input.shape->at(i).variable;
                    if (variable.empty())
                        continue;
                    const auto& form = p->args[2];
                    const auto* token = form->kind == Syntax::bracket && i + 1 < form->args.size()
                                            ? form->args[i + 1].get()
                                            : nullptr;
                    const auto& location = token && token->text == variable ? token->at : p->at;
                    if (!child.extents.insert(variable).second) {
                        child.link(hir::Edge::read, location, child.bindings.at(variable).origin);
                        if (c.options.observer && token && token->text == variable)
                            c.options.observer->read(child.bindings.at(variable).origin, location);
                        continue;
                    }
                    auto extent = child.call("extent", p->at, input.arg(), Arg::imm(i));
                    extent.type = "ℤ";
                    extent.shape = Shape{};
                    child.bind(variable, extent, location);
                }
        }
        child.unpack(p, input, typed);
    };
    param(s.left, true);
    param(s.right, false);
    if (s.effect)
        signature = with(signature, "effect", call("unit", s.at), s.at);
    if (auto match = laws.find(&s); match != laws.end()) {
        child.law = match->second;
        child.link(hir::Edge::contract, child.law->at, origin);
        child.expected = value(child.law->value);
        if (requests)
            fail(child.law->at, "a law cannot perform a request");
        if (!child.expected.form)
            fail(child.law->at, "law requires a result form");
        signature = with(signature, "returns", child.expected, child.law->at);
    }
    if (s.value) {
        child.checkpoint(s);
        child.finish(child.value(s.value));
    } else {
        if (s.body.empty() || s.body.back().kind != Statement::result)
            fail(s.at, "equation needs a final value");
        child.block(s.body);
    }
    auto packed = c.options.optimize ? packed_tag(s, child.law, child.fn) : std::string{};
    if ((direct || left_form || right_form) && c.options.optimize && !s.effect && !child.law) {
        using Parameters = ir::Function::Parameters;
        const auto plain = [](const E& p) {
            return p && p->kind == Syntax::name && p->text != "true" && p->text != "false";
        };
        if (plain(s.right) && (!s.left || plain(s.left)))
            child.fn.parameters = s.left ? Parameters::binary : Parameters::unary;
        else if (!s.left && s.right->kind == Syntax::name && s.right->text == "true")
            child.fn.parameters = Parameters::truth;
        else if (left_form && plain(s.right))
            child.fn.parameters = Parameters::form_left;
        else if (!s.left && right_form)
            child.fn.parameters = Parameters::form_right;
        else if (direct && s.left && calls(s.left, "∷") && calls(s.right, "∷"))
            child.fn.parameters = cell_pair(scalar_cell(left_pattern), scalar_cell(right));
        else if (!s.left && calls(s.right, "∷") && plain(s.right->args[1]) && right.shape) {
            if (right.shape->empty() && right.type == "ℤ")
                child.fn.parameters = Parameters::integer;
            else if (right.shape->empty() && right.type == "text")
                child.fn.parameters = Parameters::text;
            else if (right.type == "u8" && right.shape->size() == 1) {
                const auto& axis = right.shape->front();
                if (axis.length == unknown && axis.variable.empty() && axis.name.empty())
                    child.fn.parameters = Parameters::bytes;
            }
        }
    }
    auto symbol = child.fn.symbol;
    if ((left_form || right_form) && guarded_pattern(child.fn.parameters))
        c.form_bodies.emplace(&s, symbol);
    auto env = publish(child, s.at);
    unsigned tails = 0;
    if (!child.law) {
        tails = tail_calls(c.program.functions.back(), s.effect);
        if (tails)
            c.program.notes.push_back(s.name + "  stack-safe tail calls " + std::to_string(tails));
    }
    Binding f;
    if (direct) {
        // With no law or request metadata the two patterns are the
        // entire signature. Pass them directly, in source valence.
        std::string kind = "rule_";
        if (s.left)
            kind += calls(s.left, "∷") ? "c" : "p";
        if (!s.left && s.right->kind == Syntax::text && s.value &&
            (s.value->kind == Syntax::number || s.value->kind == Syntax::text ||
             s.value->kind == Syntax::character ||
             (s.value->kind == Syntax::name && (s.value->text == "true" || s.value->text == "false"))))
            kind += "literal";
        else
            kind += calls(s.right, "∷") ? "c" : "p";
        f = call(kind, s.at, Arg::addr(symbol), env.arg(), right.arg());
        fn.code.back().args[4] = left_pattern.arg();
    } else
        f = call("function", s.at, Arg::addr(symbol), env.arg(), signature.arg());
    if (c.options.optimize) {
        if (direct && !s.left && s.right->kind == Syntax::name && child.captures.size() == 1) {
            if (const auto* op = captured_index(c.program.functions.back())) {
                const auto& keys = child.captures.begin()->second;
                f = call("index_rule", s.at, f.arg(), keys.arg(), Arg::imm(op->target == "hp_member"));
                fn.code.back().args[3] = op->args[3];
                c.program.notes.push_back(s.name + "  reusable immutable key index");
            }
        }
        if (direct && tails && c.options.kernels.complete())
            if (auto loop = transform::countdown(s, c.program.functions.back())) {
                loop->symbol = c.fresh("countdown");
                f = call("countdown_kernel", s.at, f.arg(), Arg::addr(loop->symbol),
                         Arg::imm(loop->shape.encode()));
                c.program.notes.push_back(s.name + "  checked countdown " + loop->symbol);
                c.program.recurrences.push_back(std::move(*loop));
            }
        if (!child.law) {
            auto record =
                transform::record_operation(s, right.integer_pair, right.shape, c.resolutions, c.records);
            if (record)
                c.records.emplace(&s, std::move(*record));
        }
        if (direct)
            if (auto layout = transform::record_columns(s, c.program.functions.back())) {
                auto bytes = layout->size();
                f = call("column_rule", s.at, f.arg(), Arg::str(std::move(*layout)), Arg::imm(bytes));
                c.program.notes.push_back(s.name + "  shared record columns");
            }
        if (direct && (left_pattern.numeric_fields || right.numeric_fields) && calls(s.right, "∷") &&
            (!s.left || calls(s.left, "∷")) && right.shape && right.shape->empty() &&
            (!s.left || (left_pattern.shape && left_pattern.shape->empty()))) {
            auto equation = transform::column_formula(c.program.functions.back(),
                                                      {left_pattern.type, left_pattern.numeric_fields.get()},
                                                      {right.type, right.numeric_fields.get()});
            if (equation && c.options.kernels.accepts(equation->kernel)) {
                auto& map = equation->kernel;
                map.symbol = c.fresh("column_map");
                const auto size = equation->columns.size();
                f = call("column_map", s.at, f.arg(), Arg::addr(map.symbol),
                         Arg::str(std::move(equation->columns)));
                fn.code.back().args[4] = Arg::imm(size);
                c.program.notes.push_back(s.name + "  arithmetic on record columns " + map.symbol);
                c.program.kernels.push_back(std::move(map));
            }
        }
        if (direct && c.options.kernels.complete() && transform::byte_cell(s)) {
            transform::ByteCaptures tables;
            for (const auto& [name, captured] : child.captures)
                if (captured.byte_table != unknown)
                    tables.emplace(name, &c.program.byte_maps.at(captured.byte_table));
            if (auto map = transform::typed_byte_map(s, c.program.functions.back(), tables)) {
                map->symbol = c.fresh("byte_map");
                f = call("byte_kernel", s.at, f.arg(), Arg::addr(map->symbol), Arg::imm(map->dimensions()));
                if (map->mode == ByteMode::value || map->mode == ByteMode::predicate)
                    f.byte_table = c.program.byte_maps.size();
                c.program.notes.push_back(
                    s.name +
                    (map->mode == ByteMode::fields   ? "  typed byte cells and table lookup "
                     : map->mode == ByteMode::digits ? "  checked digit packing "
                                                     : "  proved all 256 byte inputs ") +
                    map->symbol);
                c.program.byte_maps.push_back(std::move(*map));
            } else if (s.right->args[2]->kind == Syntax::name) {
                if (auto pieces = transform::byte_expansion(c.program.functions.back())) {
                    f.expansion = pieces->symbol = c.fresh("expand");
                    c.program.byte_maps.push_back(std::move(*pieces));
                }
            }
        }
        auto kernel = left_form || right_form
                          ? std::nullopt
                          : transform::specialize(s, {}, c.fresh("map"), false, true, &c.resolutions);
        if (!kernel && !left_form && !right_form && child.law && !s.body.empty() &&
            s.body.front().kind == Statement::guard &&
            (child.law->value->text == "f32" || child.law->value->text == "f64"))
            kernel = transform::specialize(s, {}, c.fresh("map"), false, true, &c.resolutions,
                                           child.law->value->text);
        if (kernel && (c.options.hardware_fma || !kernel->needs_fma()) &&
            (c.options.hardware_avx2 || !kernel->needs_avx2()) && c.options.kernels.accepts(*kernel)) {
            c.program.functions.back().specialized = true;
            Binding locations;
            if (kernel->type == ir::Element::i32)
                for (auto& str : kernel->sites) {
                    auto where = call("text", s.at, Arg::str(str));
                    locations = call("push", s.at, locations.arg(), where.arg());
                }
            auto extra = locations.arg();
            std::string target = kernel->guarded() ? "guarded_map" : "specialize";
            if (kernel->replay_first) {
                extra = Arg::imm(1);
                c.program.notes.push_back(s.name + " → ordered guard replay");
            }
            if (kernel->algorithm == ir::Algorithm::matrix)
                target = "matrix_kernel";
            if (kernel->algorithm == ir::Algorithm::sum || kernel->algorithm == ir::Algorithm::dot)
                target = "sum_kernel";
            if (kernel->algorithm == ir::Algorithm::tree)
                target = "tree_kernel";
            if (kernel->algorithm == ir::Algorithm::window) {
                target = "window_kernel";
                extra = Arg::imm(kernel->width);
            }
            c.program.notes.push_back(s.name + " → " + kernel->symbol);
            f = call(target, s.at, f.arg(), Arg::addr(kernel->symbol), extra);
            if (kernel->algorithm == ir::Algorithm::map && kernel->type != ir::Element::i32 &&
                kernel->nodes.size() <= 32 && !child.law && !kernel->guarded())
                f.map = kernel->symbol;
            c.program.kernels.push_back(std::move(*kernel));
        } else if (direct && !tails && c.options.kernels.complete() &&
                   fn.code.back().target.starts_with("hp_rule_")) {
            if (auto words = transform::word_map(s, c.program.functions.back())) {
                words->symbol = c.fresh("words");
                f = call("word_kernel", s.at, f.arg(), Arg::addr(words->symbol), Arg::str(words->layout()));
                c.program.notes.push_back(s.name + "  independent fixed-width cells " + words->symbol);
                c.program.recurrences.push_back(std::move(*words));
            }
        }
    }
    f.type = "verb";
    f.effect = s.effect;
    f.forms = child.self_forms;
    f.equation = &s;
    f.pack_tag = std::move(packed);
    if (direct)
        f.body_index = c.program.functions.size() - 1;
    if (direct && left_pattern.state_fields && left_pattern.shape && left_pattern.shape->empty() && s.left &&
        calls(s.left, "∷"))
        f.state_fields = left_pattern.state_fields;
    f.contract = child.law != nullptr;
    if (c.options.optimize && !f.contract)
        f.widenings = widening_cases(s, c.program.functions.back());
    if (s.effect && child.law) {
        Reply reply{child.expected.type, child.expected.shape};
        // Extent names belong to this signature. Repeated names are
        // checked when the request completes, never unified across calls.
        if (reply.shape)
            for (auto& axis : *reply.shape)
                axis.variable.clear();
        f.reply = std::make_shared<const Reply>(std::move(reply));
    }
    if (s.gpu)
        place(f, s, s.at, child.law);
    return f;
}

void Builder::assertion(const E& x) {
    auto answer = value(x);
    if (answer.verb() || answer.form)
        fail(x->at, "expected a flag assertion");
    call("assert", x->at, answer.arg(), {}, Arg::str(render(x)));
}
void Builder::test_case(const Stmt& s) {
    Builder child(*this, s.name, s.at);
    child.test = true;
    child.allow_requests = true;
    if (s.value)
        child.assertion(s.value);
    else {
        if (std::none_of(s.body.begin(), s.body.end(),
                         [](auto& step) { return step.kind == Statement::result; }))
            fail(s.at, "test has no assertion");
        child.block(s.body);
    }
    child.finish({});
    auto symbol = child.fn.symbol;
    auto env = publish(child, s.at);
    if (c.options.mode == Mode::test) {
        call("test", s.at, Arg::addr(symbol), env.arg(), Arg::str(s.name));
        ++c.program.tests;
    }
}

void Builder::step(const Stmt& s, bool last) {
    requests = 0;
    if (s.kind == Statement::definition || s.kind == Statement::result || s.kind == Statement::guard ||
        s.kind == Statement::bind_tag)
        checkpoint(s);
    switch (s.kind) {
    case Statement::test:
        if (c.options.mode != Mode::build)
            test_case(s);
        break;
    case Statement::law:
        break;
    case Statement::definition: {
        Binding data;
        if (calls(s.value, "⍠") && !s.value->args[1]) {
            if (parent || s.name == "_")
                fail(s.at, "⍠ declares a seal at module scope");
            auto pattern = value(s.value->args[2]);
            if (requests)
                fail(s.at, "a seal declaration cannot perform a request");
            if (!pattern.form && !pattern.type.empty())
                fail(s.at, "⍠ requires a representation form");
            data = call("seal", s.at, {}, pattern.arg(), Arg::str(s.name));
            data.type = "seal";
        } else
            data = value(s.value);
        if (verb_name(s.name, s.name_at) && !data.verb() && !data.type.empty())
            fail(s.at, "expected a verb for " + s.name);
        bind(s.name, data, s.at);
        break;
    }
    case Statement::equation: {
        const auto prior_id = local.contains(s.name) ? bindings.at(s.name).origin : 0;
        const auto origin = declare(s.name, s.name_at, {"verb", nullptr, false, s.effect}, prior_id);
        auto f = rule(s, origin);
        if (local.contains(s.name)) {
            auto prior = bindings.at(s.name);
            auto cases = call("overload", s.at, prior.arg(), f.arg());
            cases.type = "verb";
            cases.origin = origin;
            cases.effect = s.effect;
            cases.widenings = widen_overloads(prior, f);
            cases.forms = prior.forms.merge(f.forms);
            if (prior.reply && f.reply && prior.reply->type == f.reply->type &&
                prior.reply->shape == f.reply->shape)
                cases.reply = prior.reply;
            install(s.name, std::move(cases));
        } else {
            bind(s.name, f, s.at, origin);
        }
        break;
    }
    case Statement::result:
        if (test)
            assertion(s.value);
        else if (!parent)
            (void)value(s.value);
        else {
            if (!last)
                fail(s.at, "unexpected value before end of equation");
            finish(value(s.value));
        }
        break;
    case Statement::guard: {
        if (test || !parent)
            fail(s.at, "guard outside an equation");
        auto condition = value(s.left);
        auto tag = call("guard", s.at, condition.arg());
        auto skip = c.fresh("guard");
        fn.code.push_back({Action::jump_unless, 0, skip, {tag.arg()}});
        finish(value(s.value));
        fn.code.push_back({Action::label, 0, skip, {}});
        break;
    }
    case Statement::bind_tag: {
        if (s.left->kind != Syntax::record || s.left->labels.size() != 1)
            fail(s.at, "↞ expects one tagged pattern");
        auto answer = value(s.value);
        auto key = Arg::str(s.left->labels[0]);
        if (!test && parent) {
            auto flag = call("tagged", s.at, answer.arg(), {}, key);
            fn.code.push_back({Action::exit_unless, 0, {}, {flag.arg(), answer.arg()}});
        }
        auto item = call("expect_tag", s.at, answer.arg(), {}, key);
        unpack(s.left->args[0], item, false);
        break;
    }
    }
}
void Builder::block(const Block& statements) {
    laws = check_laws(statements);
    for (const auto& stmt : statements)
        step(stmt, &stmt == &statements.back());
}
Binding Builder::resources(const Span& at) {
    Binding files;
    for (const auto& [name, bytes] : c.options.resources) {
        if (name.empty() || name.find('.') != name.npos || name.find('\0') != name.npos)
            throw std::invalid_argument("invalid resource field name");
        Binding value;
        // Packed constants carry their length, including any embedded zero
        // bytes. The empty vector uses the ordinary empty byte literal.
        if (bytes.empty()) {
            value = call("text", at, Arg::str(""), Arg::imm(2));
        } else {
            auto data = transform::array_literal_header(Shape{{"", bytes.size(), {}}});
            data.append(bytes);
            const auto length = data.size();
            value = call("array_literal", at, Arg::str(std::move(data)), Arg::imm(length), Arg::str("u8"));
            ++c.program.literal_arrays;
        }
        files = with(files, name, value, at);
    }
    return files;
}
void Builder::unit(const hir::Module& unit, bool entry, const hir::Modules& units) {
    validate_statements(unit.body, true);
    module = unit.module;
    aliases.clear();
    if (!c.options.bound)
        for (const auto& [alias, target] : unit.imports)
            aliases.emplace(alias, units.at(target.owner.index).module + "." + target.member);
    allow_requests = entry;
    if (entry) {
        block(unit.body);
        // Only the root's exported request equation is an application
        // entry. Importing it or running tests never performs it.
        if (c.options.mode == Mode::build || !c.options.resources.empty()) {
            auto root = std::ranges::find_if(unit.body, [](const auto& stmt) {
                return stmt.kind == Statement::equation && stmt.name == "Main" && stmt.shared && stmt.effect;
            });
            if (root != unit.body.end()) {
                if (root->left)
                    fail(root->at, "Main accepts one launch record");
                if (c.options.mode == Mode::check)
                    return;
                Binding environment;
                for (auto& [role, config] : c.options.grants) {
                    const auto pg =
                        launch::postgres_role(role) &&
                        (config.starts_with("pg:") || (role == "database" && config.starts_with("sql:pg:")) ||
                         (role == "journal" && config.starts_with("init:pg:")));
                    auto symbol = std::string(pg ? "grant_pg_" : "grant_") + role;
                    auto port = call(symbol, root->at, {}, {}, Arg::str(config));
                    environment = with(environment, role, port, root->at);
                }
                if (!c.options.resources.empty())
                    environment = with(environment, "resources", resources(root->at), root->at);
                if (!environment)
                    environment = call("unit", root->at);
                call("launch", root->at, bindings.at("Main").arg(), environment.arg());
            } else if (!c.options.grants.empty()) {
                throw std::invalid_argument("grants require an exported ⎕ Main equation");
            } else if (!c.options.resources.empty()) {
                throw std::invalid_argument("resources require an exported ⎕ Main equation");
            }
        }
        return;
    }
    laws = check_laws(unit.body);
    for (const auto& stmt : unit.body) {
        if (stmt.kind == Statement::test)
            continue;
        if (stmt.kind == Statement::result || stmt.kind == Statement::bind_tag)
            fail(stmt.at, "unexpected top-level expression in imported module");
        step(stmt, false);
    }
    std::map<std::string, Binding, std::less<>> exported;
    for (auto& s : unit.body)
        if (s.shared)
            exported[module + "." + s.name] = bindings.at(s.name);
    for (const auto& n : local) {
        if (c.options.bound)
            slots.erase(bindings.at(n).origin);
        bindings.erase(n);
    }
    local.clear();
    for (auto& [key, value] : exported)
        install(key, std::move(value));
}
void Builder::complete() {
    finish({});
    pack_columns();
    c.program.functions.push_back(std::move(fn));
}
} // namespace hap::sem
