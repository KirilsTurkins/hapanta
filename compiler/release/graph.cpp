#include "release/graph.hpp"

#include "hir/operations.hpp"
#include "hir/verify.hpp"

namespace hap::release {
namespace {
using namespace artifact;
namespace limit = hir::limit;

[[noreturn]] void reject(const char* reason) {
    throw std::invalid_argument(std::string("invalid HIR graph: ") + reason);
}

// The wire representation has no tokens, byte offsets, machine widths
// selected by the compiler or serialized C++ structures. Each fixed
// operator has a single encoding. The only omitted operand is a monadic
// application's left argument.
std::string_view fixed(Syntax kind) {
    switch (kind) {
    case Syntax::strand:
        return "‿";
    case Syntax::stack:
        return "[";
    case Syntax::label:
        return "@";
    case Syntax::range:
        return "…";
    case Syntax::lambda:
        return "{}";
    case Syntax::fork:
        return "⟦";
    case Syntax::focus:
        return "_";
    case Syntax::wildcard:
        return "·";
    default:
        return {};
    }
}
void name(Writer& out, std::string_view key) {
    const auto id = hir::name_id(key);
    out.u32(id.index | (id.verb ? 0x80000000u : 0));
    if (!id.index)
        out.text(key);
}
void term(Writer& out, const E& e) {
    if (!e) {
        out.octet(0);
        return;
    }
    out.octet(static_cast<uint8_t>(static_cast<unsigned>(e->kind) + 1));
    out.octet((e->verb ? 1 : 0) | (e->gpu ? 2 : 0));
    switch (e->kind) {
    case Syntax::name:
    case Syntax::residual:
    case Syntax::form_parameter:
        name(out, e->text);
        break;
    case Syntax::number: {
        const auto n = hir::checked_number(e->text);
        out.text(n.form);
        out.u64(n.bits);
        out.text(e->text);
        break;
    }
    case Syntax::primitive:
        out.octet(hir::opcode(hir::primitives, e->text));
        break;
    case Syntax::modifier:
        out.octet(hir::opcode(hir::modifiers, e->text));
        break;
    case Syntax::field:
    case Syntax::text:
    case Syntax::bytes:
    case Syntax::character:
        out.text(e->text);
        break;
    default:
        if (e->text != fixed(e->kind))
            reject("unexpected operator payload");
    }
    out.u32(narrow(e->labels.size()));
    for (const auto& label : e->labels)
        out.text(label);
    out.u32(narrow(e->args.size()));
    for (const auto& child : e->args)
        term(out, child);
}
void block(Writer&, const Block&);
void statement(Writer& out, const Stmt& s) {
    out.octet(static_cast<uint8_t>(s.kind));
    out.octet((s.shared ? 1 : 0) | (s.effect ? 2 : 0) | (s.gpu ? 4 : 0));
    name(out, s.name);
    term(out, s.left);
    term(out, s.right);
    term(out, s.value);
    block(out, s.body);
}
void block(Writer& out, const Block& body) {
    out.u32(narrow(body.size()));
    for (const auto& row : body)
        statement(out, row);
}

struct Decoder {
    uint32_t sites{}, terms{}, statements{}, imports{};
    size_t available = 512 * 1024 * 1024;

    void charge(size_t cost) {
        if (cost > available)
            reject("graph allocation budget");
        available -= cost;
    }
    std::string key(Reader& in) {
        const auto role = in.u32();
        if (!role) {
            auto s = in.text(limit::identifier);
            if (hir::name_id(s).index)
                reject("noncanonical private binding");
            return s;
        }
        const hir::NameId id{role & 0x7fffffffu, (role >> 31) != 0};
        if (!id.index || id.index > limit::terms)
            reject("invalid name ID");
        return id.key();
    }
    static std::string op(Reader& in, std::span<const std::string_view> values) {
        const auto id = in.octet();
        if (!id || id > values.size())
            reject("unknown operator ID");
        return std::string(values[id - 1]);
    }
    E expression(Reader& in, unsigned depth = 1) {
        const auto code = in.octet();
        if (!code)
            return {};
        if (++terms > limit::terms || depth > limit::depth ||
            code > static_cast<unsigned>(Syntax::form_parameter) + 1)
            reject("unknown term or excessive depth");
        charge(sizeof(Expr) + 32);
        auto x = std::make_shared<Expr>();
        x->kind = static_cast<Syntax>(code - 1);
        x->at.site = {++sites};
        const auto role = in.octet();
        if (role > 2)
            reject("invalid operand role");
        x->verb = role == 1;
        x->gpu = role == 2;
        switch (x->kind) {
        case Syntax::name:
        case Syntax::residual:
        case Syntax::form_parameter:
            x->text = key(in);
            break;
        case Syntax::number: {
            const auto form = in.text(8);
            const auto bits = in.u64();
            x->text = in.text(65536);
            const auto n = hir::checked_number(x->text);
            if (form != n.form || bits != n.bits)
                reject("inconsistent literal type or value");
            break;
        }
        case Syntax::field:
            x->text = in.text(limit::identifier);
            break;
        case Syntax::text:
        case Syntax::bytes:
        case Syntax::character:
            x->text = in.text(limit::literal);
            break;
        case Syntax::primitive:
            x->text = op(in, hir::primitives);
            break;
        case Syntax::modifier:
            x->text = op(in, hir::modifiers);
            break;
        default:
            x->text = fixed(x->kind);
        }
        charge(x->text.size());
        const auto labels = in.count(limit::operands, 4);
        charge(labels * sizeof(std::string));
        x->labels.reserve(labels);
        for (uint32_t i = 0; i < labels; ++i) {
            auto label = in.text(limit::identifier);
            charge(label.size());
            x->labels.push_back(std::move(label));
        }
        const auto operands = in.count(limit::operands);
        charge(operands * sizeof(E));
        x->args.reserve(operands);
        for (uint32_t i = 0; i < operands; ++i)
            x->args.push_back(expression(in, depth + 1));
        return x;
    }
    Block body(Reader& in, unsigned depth = 0) {
        const auto n = in.count(limit::statements - statements, 17);
        if (depth > limit::blocks && n)
            reject("unsupported block depth");
        statements += n;
        charge(n * sizeof(Stmt));
        Block result;
        result.reserve(n);
        for (uint32_t i = 0; i < n; ++i) {
            Stmt s;
            s.at.site = {++sites};
            s.name_at.site = {++sites};
            const auto kind = in.octet();
            const auto flags = in.octet();
            if (kind > static_cast<unsigned>(Statement::result) ||
                kind == static_cast<unsigned>(Statement::test) || flags > 7)
                reject("illegal statement or flags");
            s.kind = static_cast<Statement>(kind);
            s.shared = (flags & 1) != 0;
            s.effect = (flags & 2) != 0;
            s.gpu = (flags & 4) != 0;
            s.name = key(in);
            s.left = expression(in);
            s.right = expression(in);
            s.value = expression(in);
            s.body = body(in, depth + 1);
            result.push_back(std::move(s));
        }
        return result;
    }
    hir::Module module(View section, const Dependency& row) {
        if (sha256(section) != row.identity)
            reject("module digest does not match dependency lock");
        Reader in(section);
        hir::Module m;
        m.module = in.text();
        m.version = in.text(64);
        if (m.module != row.module || m.version != row.version)
            reject("module identity does not match dependency lock");
        const auto count = in.count(limit::imports - imports, 12);
        imports += count;
        for (uint32_t i = 0; i < count; ++i) {
            auto alias = in.text(4 * limit::identifier);
            if (!m.imports.empty() && alias <= m.imports.rbegin()->first)
                reject("duplicate or unordered import");
            hir::Export target{{in.u32()}, in.text()};
            m.imports.emplace(std::move(alias), std::move(target));
        }
        m.body = body(in);
        in.finish();
        return m;
    }
};
} // namespace

std::string family(const Stmt& s) {
    if (s.kind != Statement::law)
        return s.name;
    if (!s.left || s.left->kind != Syntax::call || s.left->args.size() != 3)
        throw std::invalid_argument("invalid standard law");
    return qualified_name(s.left->args[0]);
}

artifact::Digest fingerprint(const Stmt& s) {
    Writer out;
    statement(out, s);
    return sha256(out.data());
}

artifact::Bytes encode(const hir::Program& program, Lock& lock) {
    if (!program.published())
        throw std::invalid_argument("release encoding requires a projected graph");
    lock.clear();
    Writer out;
    out.u32(narrow(program.modules().size()));
    for (const auto& m : program.modules()) {
        Writer payload;
        payload.text(m.module);
        payload.text(m.version);
        payload.u32(narrow(m.imports.size()));
        for (const auto& [alias, target] : m.imports) {
            payload.text(alias);
            payload.u32(target.owner.index);
            payload.text(target.member);
        }
        block(payload, m.body);
        lock.push_back({m.module, m.version, sha256(payload.data())});
        out.blob(payload.data());
    }
    const auto& bindings = program.bindings();
    out.u32(bindings.slots);
    out.u32(narrow(bindings.links.size()));
    for (const auto& edge : bindings.links) {
        out.octet(static_cast<uint8_t>(edge.edge));
        out.u32(edge.at.value);
        out.u32(edge.scope.value);
        out.u32(edge.slot.value);
    }
    return out.take();
}

hir::Unchecked decode(artifact::View graph, const Lock& lock) {
    Reader in(graph);
    const auto modules = in.count(limit::modules, 4);
    if (!modules || modules != lock.size())
        reject("module count does not match lock");
    hir::Unchecked result;
    Decoder decoder;
    for (const auto& row : lock)
        result.modules.push_back(decoder.module(in.blob(), row));
    result.claimed.slots = in.u32();
    const auto links = in.count(limit::links, 13);
    if (result.claimed.slots > links)
        reject("invalid slot count");
    result.claimed.links.reserve(links);
    for (uint32_t i = 0; i < links; ++i) {
        const auto edge = in.octet();
        const auto site = in.u32();
        const auto scope = in.u32();
        const auto target = in.u32();
        if (edge > static_cast<unsigned>(hir::Edge::extent) || !site || site > decoder.sites ||
            scope > decoder.sites || target > result.claimed.slots)
            reject("invalid semantic edge");
        result.claimed.links.push_back({static_cast<hir::Edge>(edge), {site}, {scope}, {target}});
    }
    in.finish();
    return result;
}
} // namespace hap::release
