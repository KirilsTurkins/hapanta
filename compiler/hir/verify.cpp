#include "hir/verify.hpp"

#include "hir/operations.hpp"
#include "hir/version.hpp"

#include <algorithm>
#include <set>

namespace hap::hir {
namespace {
void require(bool ok, std::string_view what) {
    if (!ok)
        throw std::invalid_argument("invalid HIR " + std::string(what));
}

bool one_of(std::string_view op, std::initializer_list<std::string_view> names) {
    return std::ranges::find(names, op) != names.end();
}

void modifier(const Expr& x) {
    const auto& op = x.text;
    const auto n = x.args.size();
    require(opcode(modifiers, op) && n && x.verb, "modifier");
    require(x.args[0]->verb == (op != "⊸"), "modifier operand");
    if (one_of(op, {"/", "/₂", "\\"})) {
        require(n == 1 && x.labels.size() <= 1, "reduction");
        if (!x.labels.empty() && !identifier(x.labels[0]))
            checked_number(x.labels[0]);
        return;
    }
    require(x.labels.empty(), "modifier axis");
    if (one_of(op, {"¨", "⌸", "⍨", "∵", "⌜"}))
        require(n == 1, "unary modifier");
    else if (one_of(op, {"⍤", "⍣", "⌺"}))
        require(n == 2 || (n == 3 && op == "⍤"), "rank, repetition or window");
    else
        require(n == 2 && x.args[1]->verb == (op != "⟜"), "binary modifier");
}

void labels(const Expr& x) {
    std::set<std::string_view> seen;
    bool computed = false;
    for (size_t i = 0; i < x.labels.size(); ++i) {
        const auto& label = x.labels[i];
        if (x.kind == Syntax::computed_record) {
            require((x.args.at(i)->kind == Syntax::named_item) == label.empty(), "computed field");
            computed |= label.empty();
        }
        if (label.empty() && (x.kind == Syntax::bracket || x.kind == Syntax::computed_record))
            continue;
        require(identifier(label) && !verb_name(label, {}) && seen.insert(label).second, "label");
    }
    if (x.kind == Syntax::computed_record)
        require(computed, "computed record");
}

// Check structural preconditions before any semantic visitor is allowed
// to index arguments, dereference a pattern or dispatch on an operator.
struct Validation {
    uint32_t sites{}, terms{}, statements{}, imports{};
    void site(const Span& at) {
        require(at.site.value == ++sites && at.file.empty(), "site identity");
    }
    void term(const E& value, unsigned depth = 1, bool parameter = false, bool item = false) {
        if (!value)
            return;
        require(++terms <= limit::terms && depth <= limit::depth, "term count or depth");
        const auto& x = *value;
        require(!x.gpu ||
                    (!x.verb && !parameter && x.kind != Syntax::form_parameter &&
                     x.kind != Syntax::residual && x.kind != Syntax::named_item && x.kind != Syntax::range),
                "GPU expression placement");
        const auto& args = x.args;
        const auto n = args.size();
        site(x.at);
        require(n <= limit::operands && x.labels.size() <= limit::operands, "operand count");
        for (size_t i = 0; i < n; ++i) {
            require(args[i] || (x.kind == Syntax::call && i == 1), "missing operand");
            term(args[i], depth + 1, false, x.kind == Syntax::computed_record);
        }
        if (x.kind != Syntax::record && x.kind != Syntax::computed_record && x.kind != Syntax::bracket &&
            x.kind != Syntax::label && x.kind != Syntax::modifier)
            require(x.labels.empty(), "unexpected labels");
        auto layout = [&](size_t arity, std::string_view spelling = {}, bool verb = false) {
            require(n == arity && x.text == spelling && x.verb == verb, "operation layout");
        };
        switch (x.kind) {
        case Syntax::number:
            require(!n && !x.verb, "number");
            checked_number(x.text);
            break;
        case Syntax::character:
        case Syntax::text:
        case Syntax::bytes:
            require(!n && !x.verb && x.text.size() <= limit::literal, "literal");
            unicode(x.text);
            if (x.kind == Syntax::character)
                require(!x.text.empty() && scalar(x.text, {}).bytes == x.text.size(), "character");
            break;
        case Syntax::name:
            require(!n && (identifier(x.text, true) || one_of(x.text, {"⍺", "⍵", "_"})) &&
                        x.verb == verb_name(x.text, {}),
                    "name");
            break;
        case Syntax::primitive:
            require(!n && x.verb && opcode(primitives, x.text), "primitive");
            break;
        case Syntax::call:
            layout(3);
            require(args[0]->verb && (!args[1] || !args[1]->verb ||
                                      (args[1]->kind == Syntax::focus && args[0]->text == "⍙")),
                    "application");
            require(!args[2]->verb || args[2]->kind == Syntax::lambda || args[2]->kind == Syntax::focus ||
                        (args[1] && args[0]->kind == Syntax::primitive && args[0]->text == "⍠"),
                    "application argument");
            break;
        case Syntax::strand:
            layout(n, "‿");
            require(n >= 2 && std::ranges::none_of(args, [](const E& e) { return e->verb; }), "strand");
            break;
        case Syntax::stack:
            layout(n, "[");
            break;
        case Syntax::record:
        case Syntax::computed_record:
            layout(n);
            require(x.labels.size() == n, "field count");
            labels(x);
            break;
        case Syntax::named_item:
            layout(2);
            require(item, "named item outside a record");
            break;
        case Syntax::dynamic_field:
            layout(2);
            break;
        case Syntax::field:
            require(n == 1 && !args.front()->verb && identifier(x.text) && x.verb == verb_name(x.text, {}),
                    "field");
            break;
        case Syntax::bracket:
            layout(n);
            require(n > 1 && !args.front()->verb && x.labels.size() == n - 1, "selector count");
            labels(x);
            break;
        case Syntax::label:
            layout(1, "@");
            labels(x);
            break;
        case Syntax::range:
            layout(2, "…");
            break;
        case Syntax::lambda:
            layout(1, "{}", true);
            break;
        case Syntax::modifier:
            modifier(x);
            break;
        case Syntax::fork:
            layout(3, "⟦", true);
            require(std::ranges::all_of(args, [](const E& e) { return e->verb; }), "fork");
            break;
        case Syntax::focus:
            layout(1, "_", true);
            break;
        case Syntax::wildcard:
            layout(0, "·");
            break;
        case Syntax::residual:
        case Syntax::form_parameter:
            require(parameter && !n && !x.verb &&
                        (identifier(x.text, true) || (x.kind == Syntax::residual && x.text == "_")) &&
                        (x.kind == Syntax::residual || !verb_name(x.text, {})),
                    "parameter");
            break;
        default:
            require(false, "unknown operation");
        }
    }

    void block(const Block& body, unsigned depth = 0) {
        require(depth <= limit::blocks, "block depth");
        std::map<std::string_view, unsigned> overloads;
        uint64_t comparisons = 0;
        for (const auto& s : body) {
            require(++statements <= limit::statements, "statement count");
            site(s.at);
            site(s.name_at);
            const bool equation = s.kind == Statement::equation;
            const bool definition = s.kind == Statement::definition;
            require(!s.shared || (!depth && (definition || equation)), "export");
            require(!s.effect || equation || s.kind == Statement::law, "effect");
            require(!s.gpu || (equation && !s.effect), "GPU equation placement");
            require(!s.right == !equation && (s.value != nullptr) == s.body.empty(), "body");
            require(equation || s.body.empty(), "nested block");
            require((equation || definition) == !s.name.empty(), "declaration name");
            if (definition || equation) {
                require(identifier(s.name, true) || (definition && !s.shared && s.name == "_"),
                        "binding identifier");
                require(equation || !s.left, "definition");
                if (equation) {
                    require(verb_name(s.name, {}), "equation name");
                    comparisons += overloads[s.name]++;
                    require(comparisons <= 8'000'000, "overload complexity");
                }
            } else if (s.kind == Statement::result) {
                require(!s.left, "result");
            } else {
                require((s.kind == Statement::law || s.kind == Statement::bind_tag ||
                         (depth && s.kind == Statement::guard)) &&
                            s.left,
                        "guard, tag or law");
            }
            term(s.left, 1, equation);
            if (s.kind == Statement::law)
                require(s.left->kind == Syntax::call, "law target");
            term(s.right, 1, equation);
            term(s.value);
            if (!s.body.empty())
                block(s.body, depth + 1);
        }
    }
};

bool module_name(std::string_view key) {
    if (key.empty() || key.size() > limit::identifier || key.find('/') == key.npos ||
        key.find_first_of("\\:") != key.npos)
        return false;
    while (true) {
        const auto end = key.find('/');
        const auto part = key.substr(0, end);
        if (part.empty() || part == "." || part == ".." ||
            std::ranges::any_of(part, [](unsigned char ch) { return ch < 32 || ch == 127; }))
            return false;
        if (end == key.npos)
            return true;
        key.remove_prefix(end + 1);
    }
}
std::string_view owner(std::string_view key) {
    return key.substr(0, key.rfind('/'));
}

bool path(std::string_view name) {
    if (name.size() > limit::identifier * 4)
        return false;
    size_t parts = 0;
    while (true) {
        const auto dot = name.find('.');
        if (!identifier(name.substr(0, dot)) || ++parts > 4)
            return false;
        if (dot == name.npos)
            return parts >= 3;
        name.remove_prefix(dot + 1);
    }
}
} // namespace

void validate(const Modules& modules) {
    require(!modules.empty() && modules.size() <= limit::modules, "module count");
    require(!modules.back().standard(), "standard module at application root");
    Validation check;
    std::set<std::string_view> identities;
    std::map<std::string_view, std::string_view> versions;
    std::vector<std::set<std::string_view>> visible(modules.size());
    std::vector<bool> used(modules.size());
    for (size_t i = 0; i < modules.size(); ++i) {
        const auto& unit = modules[i];
        const auto& key = unit.module;
        const auto standalone = i + 1 == modules.size() ? "$file/application" : "$file/" + std::to_string(i);
        require(module_name(key) && (unit.standard() || key == standalone || key.front() != '$') &&
                    identities.insert(key).second,
                "module identity");
        unicode(key);
        require(unit.version.empty() || (!unit.standard() && library_version(unit.version)),
                "module release version");
        if (!unit.standard()) {
            const auto [entry, inserted] = versions.try_emplace(owner(key), unit.version);
            require(inserted || entry->second == unit.version, "inconsistent package versions");
        }
        for (const auto& [alias, target] : unit.imports) {
            const auto from = target.owner.index;
            require(++check.imports <= limit::imports && from < i && path(alias) &&
                        visible[from].contains(target.member) &&
                        alias.substr(alias.rfind('.') + 1) == target.member,
                    "import target or visibility");
            require(!modules[from].module.starts_with("$internal/") || unit.standard(),
                    "private standard import");
            if (!unit.standard() && !modules[from].standard()) {
                const std::string_view name = alias;
                const auto first = name.find('.');
                const auto last = name.rfind('.');
                const std::string_view other = modules[from].module;
                require(first < last && name.find('.', first + 1) == last &&
                            (other.starts_with("$file/") ||
                             name.substr(first + 1, last - first - 1) == other.substr(other.rfind('/') + 1)),
                        "module alias mismatch");
                if (name.substr(0, first) == "here")
                    require(owner(key) == owner(other), "foreign same-package import");
            }
            used[from] = true;
        }
        check.block(unit.body);
        for (const auto& s : unit.body)
            if (s.shared)
                visible[i].insert(s.name);
    }
    used.back() = true;
    require(std::ranges::all_of(used, [](bool hit) { return hit; }), "unreachable module");
}
} // namespace hap::hir
